// SPDX-License-Identifier: Apache-2.0
#include "cx/decimal_integer_chars.hpp"

#include <limits>

namespace cx::detail {

decimal_integer_to_chars_result format_decimal_magnitude(
    char* first, char* last, std::uintmax_t magnitude, bool negative) noexcept {
    char digits[std::numeric_limits<std::uintmax_t>::digits10 + 1];
    unsigned count = 0;
    do {
        digits[count++] = static_cast<char>('0' + magnitude % 10);
        magnitude /= 10;
    } while (magnitude != 0);

    const unsigned required = count + static_cast<unsigned>(negative);
    char* end = first;
    for (unsigned i = 0; i < required; ++i) {
        if (end == last)
            return {last, decimal_integer_errc::insufficient_space};
        ++end;
    }
    char* out = first;
    if (negative)
        *out++ = '-';
    while (count != 0)
        *out++ = digits[--count];
    return {out, decimal_integer_errc::none};
}

decimal_magnitude_result parse_decimal_magnitude(
    const char* first, const char* last, std::uintmax_t positive_limit,
    std::uintmax_t negative_limit, bool allow_negative) noexcept {
    const char* p = first;
    bool negative = false;
    if (allow_negative && p != last && *p == '-') {
        negative = true;
        ++p;
    }
    if (p == last || *p < '0' || *p > '9')
        return {first, decimal_integer_errc::invalid_argument, 0, false};

    const auto limit = negative ? negative_limit : positive_limit;
    const auto cutoff = limit / 10;
    const auto remainder = limit % 10;
    std::uintmax_t magnitude = 0;
    bool overflow = false;
    do {
        const auto digit = static_cast<unsigned>(*p - '0');
        if (!overflow) {
            if (magnitude > cutoff || (magnitude == cutoff && digit > remainder))
                overflow = true;
            else
                magnitude = magnitude * 10 + digit;
        }
        ++p;
    } while (p != last && *p >= '0' && *p <= '9');

    return {p, overflow ? decimal_integer_errc::result_out_of_range
                        : decimal_integer_errc::none, magnitude, negative};
}

} // namespace cx::detail
