#include "number_parse.hpp"

#include <limits>

namespace cxc { namespace interpret {
namespace {

bool ascii_space(std::uint8_t c) noexcept {
    return c == ' ' || (c >= '\t' && c <= '\r');
}

int digit_value(std::uint8_t c) noexcept {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return -1;
}

class NumberReader {
    Memory& memory_;
    Address source_;
public:
    NumberReader(Memory& memory, Address source) : memory_(memory), source_(source) {}

    Result<Address> address(std::size_t offset) const {
        if (offset > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))
            return Result<Address>::failure(ErrorCode::bounds, "integer text offset exceeds address range");
        return memory_.advance(source_, static_cast<std::int64_t>(offset));
    }

    Result<std::uint8_t> byte(std::size_t offset) const {
        if (offset >= memory_.byte_limit())
            return Result<std::uint8_t>::failure(ErrorCode::bounds, "integer text scan exceeded memory byte limit");
        auto at = address(offset);
        if (!at) return Result<std::uint8_t>::failure(at.error);
        auto value = memory_.load(*at, lowir::TypeKind::U8);
        if (!value) return Result<std::uint8_t>::failure(value.error);
        return Result<std::uint8_t>::success(static_cast<std::uint8_t>(value->bits));
    }
};

Result<NumberParseResult> parse_integer(Memory& memory, Address source, int base,
                                        unsigned width, bool is_signed) {
    using R = Result<NumberParseResult>;
    NumberParseResult result;
    result.end = source;
    if (base != 0 && (base < 2 || base > 36)) {
        result.status = NumberParseStatus::invalid_base;
        return R::success(result);
    }
    if (width == 0 || width > 64) {
        result.status = NumberParseStatus::invalid_width;
        return R::success(result);
    }

    NumberReader reader(memory, source);
    std::size_t pos = 0;
    auto current = reader.byte(pos);
    if (!current) return R::failure(current.error);
    while (ascii_space(*current)) {
        current = reader.byte(++pos);
        if (!current) return R::failure(current.error);
    }
    bool negative = false;
    if (*current == '+' || *current == '-') {
        negative = *current == '-';
        current = reader.byte(++pos);
        if (!current) return R::failure(current.error);
    }

    if (*current == '0' && (base == 0 || base == 16)) {
        auto next = reader.byte(pos + 1);
        if (!next) return R::failure(next.error);
        if (*next == 'x' || *next == 'X') {
            auto following = reader.byte(pos + 2);
            if (!following) return R::failure(following.error);
            const int digit = digit_value(*following);
            if (digit >= 0 && digit < 16) {
                base = 16;
                pos += 2;
                current = following;
            }
        }
    }
    if (base == 0) base = *current == '0' ? 8 : 10;

    const std::uint64_t mask = width == 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << width) - 1;
    const std::uint64_t sign_bit = std::uint64_t{1} << (width - 1);
    const std::uint64_t limit = is_signed ? (negative ? sign_bit : sign_bit - 1) : mask;
    const auto radix = static_cast<std::uint64_t>(base);
    const std::uint64_t cutoff = limit / radix;
    const std::uint64_t cutlim = limit % radix;
    std::uint64_t magnitude = 0;
    bool any = false;
    bool overflow = false;
    for (;;) {
        const int digit = digit_value(*current);
        if (digit < 0 || digit >= base) break;
        any = true;
        const auto d = static_cast<std::uint64_t>(digit);
        if (!overflow) {
            if (magnitude > cutoff || (magnitude == cutoff && d > cutlim)) {
                overflow = true;
                magnitude = limit;
            } else {
                magnitude = magnitude * radix + d;
            }
        }
        current = reader.byte(++pos);
        if (!current) return R::failure(current.error);
    }
    if (!any) return R::success(result);

    auto end = reader.address(pos);
    if (!end) return R::failure(end.error);
    result.end = *end;
    result.status = overflow ? NumberParseStatus::out_of_range : NumberParseStatus::ok;
    // Unsigned conversion negates in the destination type unless the
    // magnitude overflowed, in which case the maximum is returned.
    result.bits = negative && !(overflow && !is_signed)
        ? (std::uint64_t{0} - magnitude) & mask : magnitude;
    return R::success(result);
}

} // namespace

Result<NumberParseResult> parse_signed_integer(Memory& memory, Address source,
                                                int base, unsigned width) {
    return parse_integer(memory, source, base, width, true);
}

Result<NumberParseResult> parse_unsigned_integer(Memory& memory, Address source,
                                                  int base, unsigned width) {
    return parse_integer(memory, source, base, width, false);
}

Result<NumberParseResult> number_atoi(Memory& memory, Address source, unsigned int_width) {
    return parse_signed_integer(memory, source, 10, int_width);
}

Result<NumberParseResult> number_strtol(Memory& memory, Address source, int base, unsigned long_width) {
    return parse_signed_integer(memory, source, base, long_width);
}

Result<NumberParseResult> number_strtoll(Memory& memory, Address source, int base, unsigned long_long_width) {
    return parse_signed_integer(memory, source, base, long_long_width);
}

Result<NumberParseResult> number_strtoul(Memory& memory, Address source, int base, unsigned long_width) {
    return parse_unsigned_integer(memory, source, base, long_width);
}

Result<NumberParseResult> number_strtoull(Memory& memory, Address source, int base, unsigned long_long_width) {
    return parse_unsigned_integer(memory, source, base, long_long_width);
}

} } // namespace cxc::interpret
