#include "wide_number_calls.hpp"

#include <limits>

namespace cxc::interpret {
namespace {

bool wide_space(std::uint32_t c) noexcept {
    return c == ' ' || (c >= '\t' && c <= '\r');
}

int wide_digit(std::uint32_t c) noexcept {
    if (c >= '0' && c <= '9') return static_cast<int>(c - '0');
    if (c >= 'a' && c <= 'z') return static_cast<int>(c - 'a' + 10);
    if (c >= 'A' && c <= 'Z') return static_cast<int>(c - 'A' + 10);
    return -1;
}

std::uint64_t width_mask(unsigned width) noexcept {
    return width == 64 ? std::numeric_limits<std::uint64_t>::max()
                       : (std::uint64_t{1} << width) - 1;
}

// Read individual target bytes through Memory so every access checks symbolic
// bounds and initialization. The target representation here is little endian.
class WideCursor {
    Memory& memory_;
    Address source_;
    unsigned bytes_;
public:
    WideCursor(Memory& memory, Address source, unsigned bytes)
        : memory_(memory), source_(source), bytes_(bytes) {}

    Result<Address> address(std::uint64_t offset) const {
        const auto max = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
        if (offset > max || offset > memory_.byte_limit())
            return Result<Address>::failure(ErrorCode::limit, "wide number scan limit");
        if (offset == 0) return Result<Address>::success(source_);
        return memory_.advance(source_, static_cast<std::int64_t>(offset));
    }

    Result<std::uint32_t> read(std::uint64_t offset) const {
        const auto limit = memory_.byte_limit();
        if (offset > limit || bytes_ > limit - offset)
            return Result<std::uint32_t>::failure(ErrorCode::limit, "wide number scan limit");
        std::uint32_t unit = 0;
        for (unsigned i = 0; i < bytes_; ++i) {
            auto a = address(offset + i);
            if (!a) return Result<std::uint32_t>::failure(a.error);
            auto b = memory_.load(*a, lowir::TypeKind::U8);
            if (!b) return Result<std::uint32_t>::failure(b.error);
            unit |= static_cast<std::uint32_t>(b->bits & 0xffu) << (8 * i);
        }
        return Result<std::uint32_t>::success(unit);
    }
};

Result<NumberParseResult> parse_wide_integer(Memory& memory, Address source,
                                            int base, unsigned bytes,
                                            unsigned width, bool is_signed) {
    using R = Result<NumberParseResult>;
    NumberParseResult result;
    result.end = source;
    if (base != 0 && (base < 2 || base > 36)) {
        result.status = NumberParseStatus::invalid_base;
        return R::success(result);
    }
    if ((bytes != 2 && bytes != 4) || width == 0 || width > 64) {
        result.status = NumberParseStatus::invalid_width;
        return R::success(result);
    }

    WideCursor cursor(memory, source, bytes);
    std::uint64_t pos = 0;
    auto ch = cursor.read(pos);
    if (!ch) return R::failure(ch.error);
    while (wide_space(*ch)) {
        pos += bytes;
        ch = cursor.read(pos);
        if (!ch) return R::failure(ch.error);
    }
    bool negative = false;
    if (*ch == '+' || *ch == '-') {
        negative = *ch == '-';
        pos += bytes;
        ch = cursor.read(pos);
        if (!ch) return R::failure(ch.error);
    }

    int radix = base;
    if (*ch == '0') {
        if (radix == 0 || radix == 16) {
            auto next = cursor.read(pos + bytes);
            if (!next) return R::failure(next.error);
            if (*next == 'x' || *next == 'X') {
                auto first = cursor.read(pos + 2 * bytes);
                if (!first) return R::failure(first.error);
                const int d = wide_digit(*first);
                if (d >= 0 && d < 16) {
                    radix = 16;
                    pos += 2 * bytes;
                    ch = std::move(first);
                }
            }
        }
        if (radix == 0) radix = 8;
    }
    if (radix == 0) radix = 10;

    const auto mask = width_mask(width);
    const auto sign_bit = std::uint64_t{1} << (width - 1);
    const auto limit = is_signed ? (negative ? sign_bit : sign_bit - 1) : mask;
    const auto divisor = static_cast<std::uint64_t>(radix);
    std::uint64_t magnitude = 0;
    bool any = false;
    bool overflow = false;
    for (;;) {
        const int digit = wide_digit(*ch);
        if (digit < 0 || digit >= radix) break;
        any = true;
        const auto d = static_cast<std::uint64_t>(digit);
        if (!overflow) {
            if (d > limit || magnitude > (limit - d) / divisor) {
                overflow = true;
                magnitude = limit;
            } else {
                magnitude = magnitude * divisor + d;
            }
        }
        pos += bytes;
        ch = cursor.read(pos);
        if (!ch) return R::failure(ch.error);
    }
    if (!any) return R::success(result);

    auto end = cursor.address(pos);
    if (!end) return R::failure(end.error);
    result.end = *end;
    result.status = overflow ? NumberParseStatus::out_of_range : NumberParseStatus::ok;
    if (overflow) {
        result.bits = is_signed && negative ? sign_bit : limit;
    } else {
        result.bits = (negative ? std::uint64_t{0} - magnitude : magnitude) & mask;
    }
    return R::success(result);
}

} // namespace

Result<NumberParseResult> wide_wcstol(Memory& m, Address s, int b, unsigned w, unsigned n) {
    return parse_wide_integer(m, s, b, w, n, true);
}
Result<NumberParseResult> wide_wcstoul(Memory& m, Address s, int b, unsigned w, unsigned n) {
    return parse_wide_integer(m, s, b, w, n, false);
}
Result<NumberParseResult> wide_wcstoll(Memory& m, Address s, int b, unsigned w, unsigned n) {
    return parse_wide_integer(m, s, b, w, n, true);
}
Result<NumberParseResult> wide_wcstoull(Memory& m, Address s, int b, unsigned w, unsigned n) {
    return parse_wide_integer(m, s, b, w, n, false);
}

} // namespace cxc::interpret
