#include "float_parse_calls.hpp"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>

namespace cxc { namespace interpret {
namespace {

bool ascii_space(std::uint8_t c) noexcept {
    return c == ' ' || (c >= '\t' && c <= '\r');
}

class FloatReader {
    Memory& memory_;
    Address source_;
public:
    FloatReader(Memory& memory, Address source) : memory_(memory), source_(source) {}

    Result<Address> address(std::size_t offset) const {
        if (offset > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
            return Result<Address>::failure(ErrorCode::bounds, "floating text offset exceeds address range");
        return memory_.advance(source_, static_cast<std::int64_t>(offset));
    }

    Result<std::uint8_t> byte(std::size_t offset) const {
        if (offset >= memory_.byte_limit())
            return Result<std::uint8_t>::failure(ErrorCode::bounds, "floating text scan exceeded memory byte limit");
        auto at = address(offset);
        if (!at) return Result<std::uint8_t>::failure(at.error);
        auto value = memory_.load(*at, lowir::TypeKind::U8);
        if (!value) return Result<std::uint8_t>::failure(value.error);
        return Result<std::uint8_t>::success(static_cast<std::uint8_t>(value->bits));
    }
};

bool match_word(const std::string& s, std::size_t pos, const char* word) {
    const std::size_t n = std::strlen(word);
    if (s.size() - pos < n) return false;
    for (std::size_t i = 0; i < n; ++i) {
        char c = s[pos + i];
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        if (c != word[i]) return false;
    }
    return true;
}

bool decimal_prefix(const std::string& s, std::size_t begin, std::size_t& end) {
    std::size_t p = begin;
    bool digits = false;
    while (p < s.size() && s[p] >= '0' && s[p] <= '9') { digits = true; ++p; }
    if (p < s.size() && s[p] == '.') {
        ++p;
        while (p < s.size() && s[p] >= '0' && s[p] <= '9') { digits = true; ++p; }
    }
    if (!digits) return false;
    const std::size_t mantissa_end = p;
    if (p < s.size() && (s[p] == 'e' || s[p] == 'E')) {
        std::size_t q = p + 1;
        if (q < s.size() && (s[q] == '+' || s[q] == '-')) ++q;
        const std::size_t exponent_start = q;
        while (q < s.size() && s[q] >= '0' && s[q] <= '9') ++q;
        if (q != exponent_start) p = q;
        else p = mantissa_end;
    }
    end = p;
    return true;
}

bool special_prefix(const std::string& s, std::size_t begin, std::size_t& end) {
    std::size_t p = begin;
    if (match_word(s, p, "infinity")) { end = p + 8; return true; }
    if (match_word(s, p, "inf")) { end = p + 3; return true; }
    if (match_word(s, p, "nan")) {
        p += 3;
        if (p < s.size() && s[p] == '(') {
            std::size_t q = p + 1;
            while (q < s.size()) {
                const unsigned char c = static_cast<unsigned char>(s[q]);
                if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                    (c >= '0' && c <= '9') || c == '_') ++q;
                else break;
            }
            if (q < s.size() && s[q] == ')') p = q + 1;
        }
        end = p;
        return true;
    }
    return false;
}

Result<FloatParseResult> make_result(FloatParseStatus status, double value,
                                     lowir::TypeKind kind, Address end) {
    auto scalar = make_float(kind, value);
    if (!scalar) return Result<FloatParseResult>::failure(scalar.error);
    FloatParseResult result;
    result.status = status;
    result.value = *scalar;
    result.end = end;
    return Result<FloatParseResult>::success(result);
}

} // namespace

Result<FloatParseResult> parse_float(Memory& memory, Address source, unsigned width) {
    using R = Result<FloatParseResult>;
    if (width != 32 && width != 64) {
        FloatParseResult result;
        result.status = FloatParseStatus::invalid_width;
        result.end = source;
        return R::success(result);
    }
    const auto kind = width == 32 ? lowir::TypeKind::F32 : lowir::TypeKind::F64;
    FloatReader reader(memory, source);
    std::string text;
    text.reserve(64);
    bool terminated = false;
    for (std::size_t i = 0; i < memory.byte_limit(); ++i) {
        auto c = reader.byte(i);
        if (!c) return R::failure(c.error);
        if (*c == 0) { terminated = true; break; }
        text.push_back(static_cast<char>(*c));
    }
    if (!terminated)
        return R::failure(ErrorCode::bounds, "floating text scan exceeded memory byte limit before NUL terminator");

    std::size_t p = 0;
    while (p < text.size() && ascii_space(static_cast<std::uint8_t>(text[p]))) ++p;
    std::size_t number_start = p;
    if (p < text.size() && (text[p] == '+' || text[p] == '-')) ++p;
    const std::size_t signed_start = number_start;
    std::size_t conversion_end = 0;
    if (special_prefix(text, p, conversion_end)) {
        conversion_end += p;
    } else if (decimal_prefix(text, p, conversion_end)) {
        conversion_end += p;
    } else {
        FloatParseResult result;
        result.status = FloatParseStatus::no_conversion;
        result.value = Scalar{kind, 0};
        result.end = source;
        return R::success(result);
    }

    // Parse only the grammar-validated prefix using the host C locale parser,
    // then store through make_float so F32 is rounded to its target format.
    const std::string token = text.substr(signed_start, conversion_end - signed_start);
    char* parsed_end = nullptr;
    const double parsed = std::strtod(token.c_str(), &parsed_end);
    (void)parsed_end;
    bool range = false;
    if (width == 32 && std::isfinite(parsed) && std::fabs(parsed) > std::numeric_limits<float>::max()) range = true;
    if (width == 32 && parsed != 0.0 && std::isfinite(parsed) && static_cast<float>(parsed) == 0.0f) range = true;
    if (width == 64 && (std::isinf(parsed) || (parsed == 0.0 && token.find_first_of("123456789") != std::string::npos)) &&
        token.find_first_of("eE") != std::string::npos) range = true;

    auto end = reader.address(conversion_end);
    if (!end) return R::failure(end.error);
    return make_result(range ? FloatParseStatus::out_of_range : FloatParseStatus::ok,
                       parsed, kind, *end);
}

Result<FloatParseResult> number_strtof(Memory& memory, Address source) {
    return parse_float(memory, source, 32);
}

Result<FloatParseResult> number_strtod(Memory& memory, Address source) {
    return parse_float(memory, source, 64);
}

} } // namespace cxc::interpret
