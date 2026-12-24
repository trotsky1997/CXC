#include "scan_format_calls.hpp"

#include <cctype>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace cxc { namespace interpret {
namespace {

struct ByteRead {
    bool end = false;
    std::uint8_t value = 0;
};

Result<ByteRead> read_byte(Memory& memory, Address base, std::size_t offset) {
    if (offset >= memory.byte_limit())
        return Result<ByteRead>::failure(ErrorCode::limit, "scan string exceeds memory byte limit");
    auto at = memory.advance(base, static_cast<std::int64_t>(offset));
    if (!at) return Result<ByteRead>::failure(at.error);
    auto loaded = memory.load(*at, lowir::TypeKind::U8);
    if (!loaded) return Result<ByteRead>::failure(loaded.error);
    const auto value = static_cast<std::uint8_t>(loaded->bits & 0xffu);
    return Result<ByteRead>::success({value == 0, value});
}

Result<std::vector<std::uint8_t>> read_string(Memory& memory, Address start) {
    std::vector<std::uint8_t> out;
    for (std::size_t i = 0; i < memory.byte_limit(); ++i) {
        auto byte = read_byte(memory, start, i);
        if (!byte) return Result<std::vector<std::uint8_t>>::failure(byte.error);
        if (byte->end) return Result<std::vector<std::uint8_t>>::success(std::move(out));
        out.push_back(byte->value);
    }
    return Result<std::vector<std::uint8_t>>::failure(ErrorCode::limit,
                                                       "unterminated scan string exceeds memory byte limit");
}

bool space(std::uint8_t c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

Result<bool> write_bytes(Memory& memory, Address destination,
                         const std::vector<std::uint8_t>& bytes) {
    auto result = memory.write_bytes(destination, bytes);
    if (!result) return Result<bool>::failure(result.error);
    return Result<bool>::success(true);
}

Result<bool> write_number(Memory& memory, Address destination, std::uint64_t bits,
                          lowir::TypeKind kind) {
    auto scalar = make_integer(kind, bits);
    if (!scalar) return Result<bool>::failure(scalar.error);
    return memory.store(destination, *scalar);
}

bool digit_for(std::uint8_t c, unsigned base, unsigned& digit) {
    if (c >= '0' && c <= '9') digit = c - '0';
    else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
    else return false;
    return digit < base;
}

Result<std::uint64_t> parse_number(const std::vector<std::uint8_t>& input,
                                   std::size_t& pos, unsigned base, bool is_signed,
                                   bool& matched) {
    matched = false;
    std::size_t p = pos;
    bool negative = false;
    if (p < input.size() && (input[p] == '+' || input[p] == '-')) {
        negative = input[p] == '-';
        ++p;
    }
    std::uint64_t value = 0;
    std::size_t digits = 0;
    for (; p < input.size(); ++p) {
        unsigned d = 0;
        if (!digit_for(input[p], base, d)) break;
        if (value > (std::numeric_limits<std::uint32_t>::max() - d) / base)
            return Result<std::uint64_t>::failure(ErrorCode::overflow, "scanned integer is outside 32-bit range");
        value = value * base + d;
        ++digits;
    }
    if (digits == 0) return Result<std::uint64_t>::success(0);
    if (is_signed) {
        const std::uint64_t maximum = negative ? 2147483648ull : 2147483647ull;
        if (value > maximum)
            return Result<std::uint64_t>::failure(ErrorCode::overflow, "scanned signed integer is outside 32-bit range");
        if (negative) value = (0u - value) & 0xffffffffu;
    }
    pos = p;
    matched = true;
    return Result<std::uint64_t>::success(value);
}

} // namespace

Result<std::size_t> scan_format_call(Memory& memory, Address source, Address format,
                                     const std::vector<RuntimeValue>& arguments) {
    auto input_result = read_string(memory, source);
    if (!input_result) return Result<std::size_t>::failure(input_result.error);
    auto format_result = read_string(memory, format);
    if (!format_result) return Result<std::size_t>::failure(format_result.error);
    const auto& input = *input_result;
    const auto& fmt = *format_result;
    std::size_t ip = 0, fp = 0, arg = 0, assigned = 0;

    auto destination = [&]() -> Result<Address> {
        if (arg >= arguments.size())
            return Result<Address>::failure(ErrorCode::malformed, "missing destination argument for scan conversion");
        const auto* address = std::get_if<Address>(&arguments[arg++]);
        if (!address)
            return Result<Address>::failure(ErrorCode::type, "scan destination argument must be an address");
        return Result<Address>::success(*address);
    };

    while (fp < fmt.size()) {
        const std::uint8_t fc = fmt[fp++];
        if (space(fc)) {
            while (fp < fmt.size() && space(fmt[fp])) ++fp;
            while (ip < input.size() && space(input[ip])) ++ip;
            continue;
        }
        if (fc != '%') {
            if (ip >= input.size() || input[ip] != fc) break;
            ++ip;
            continue;
        }
        if (fp >= fmt.size())
            return Result<std::size_t>::failure(ErrorCode::malformed, "trailing percent in scan format");
        if (fmt[fp] == '%') {
            ++fp;
            if (ip >= input.size() || input[ip] != '%') break;
            ++ip;
            continue;
        }
        std::size_t width = 0;
        while (fp < fmt.size() && fmt[fp] >= '0' && fmt[fp] <= '9') {
            const unsigned d = fmt[fp++] - '0';
            if (width > (memory.byte_limit() - d) / 10)
                return Result<std::size_t>::failure(ErrorCode::limit, "scan field width exceeds memory byte limit");
            width = width * 10 + d;
        }
        if (fp >= fmt.size())
            return Result<std::size_t>::failure(ErrorCode::malformed, "missing scan conversion after field width");
        const std::uint8_t conversion = fmt[fp++];
        if (conversion != 'd' && conversion != 'u' && conversion != 'x' &&
            conversion != 'c' && conversion != 's')
            return Result<std::size_t>::failure(ErrorCode::unsupported, "unsupported scan conversion");
        if ((conversion == 'c' || conversion == 's') && width == 0) {
            if (conversion == 'c') width = 1;
            else return Result<std::size_t>::failure(ErrorCode::malformed, "%s requires an explicit positive width");
        }
        auto dest = destination();
        if (!dest) return Result<std::size_t>::failure(dest.error);

        if (conversion == 'c') {
            if (input.size() - ip < width) break;
            std::vector<std::uint8_t> bytes(input.begin() + static_cast<std::ptrdiff_t>(ip),
                                            input.begin() + static_cast<std::ptrdiff_t>(ip + width));
            auto stored = write_bytes(memory, *dest, bytes);
            if (!stored) return Result<std::size_t>::failure(stored.error);
            ip += width;
            ++assigned;
        } else if (conversion == 's') {
            std::size_t count = 0;
            while (ip + count < input.size() && !space(input[ip + count]) && count < width) ++count;
            if (count == 0) break;
            std::vector<std::uint8_t> bytes(input.begin() + static_cast<std::ptrdiff_t>(ip),
                                            input.begin() + static_cast<std::ptrdiff_t>(ip + count));
            bytes.push_back(0);
            auto stored = write_bytes(memory, *dest, bytes);
            if (!stored) return Result<std::size_t>::failure(stored.error);
            ip += count;
            ++assigned;
        } else {
            while (ip < input.size() && space(input[ip])) ++ip;
            bool matched = false;
            const unsigned base = conversion == 'x' ? 16u : 10u;
            auto parsed = parse_number(input, ip, base, conversion == 'd', matched);
            if (!parsed) return Result<std::size_t>::failure(parsed.error);
            if (!matched) break;
            auto stored = write_number(memory, *dest, *parsed,
                                       conversion == 'd' ? lowir::TypeKind::I32 : lowir::TypeKind::U32);
            if (!stored) return Result<std::size_t>::failure(stored.error);
            ++assigned;
        }
    }
    return Result<std::size_t>::success(assigned);
}

} } // namespace cxc::interpret
