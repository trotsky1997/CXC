// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cx/decimal_digits_core.hpp>
#include <cstdint>
#include <string>

namespace cx::rt {
namespace stream_number_detail {

// Keep the output private until every allocation succeeds. In particular,
// no public string append or resize failure can trap during formatting.
struct text {
    std::string bytes;

    bool append(const char* data, std::size_t count) noexcept {
        return native_char_string_access::try_append_bytes(bytes, data, count);
    }

    bool zeros(std::size_t count) noexcept {
        const char* block = "0000000000000000000000000000000000000000000000000000000000000000";
        while (count >= 64) {
            if (!append(block, 64)) return false;
            count -= 64;
        }
        return append(block, count);
    }

    bool exponent(char mark, int value) noexcept {
        char digits[6]; // p-1022 or e+308
        unsigned i = sizeof digits;
        unsigned magnitude = static_cast<unsigned>(value < 0 ? -value : value);
        do {
            digits[--i] = static_cast<char>('0' + magnitude % 10);
            magnitude /= 10;
        } while (magnitude);
        if ((mark == 'e' || mark == 'E') && i == sizeof digits - 1) digits[--i] = '0';
        digits[--i] = value < 0 ? '-' : '+';
        digits[--i] = mark;
        return append(digits + i, sizeof digits - i);
    }

    // iostream hexfloat ignores precision. Keep binary64 subnormals at
    // exponent -1022 as in Linux %a, and remove trailing hex zeros.
    bool hex(std::uint64_t significand, int power, bool upper, bool showpoint) noexcept {
        const char* alphabet = upper ? "0123456789ABCDEF" : "0123456789abcdef";
        char digits[14];
        for (unsigned i = 0; i < 14; ++i)
            digits[i] = alphabet[(significand >> (52 - 4 * i)) & 15];
        unsigned end = 14;
        while (end > 1 && digits[end - 1] == '0') --end;
        if (!append(upper ? "0X" : "0x", 2) || !append(digits, 1)) return false;
        if ((end > 1 || showpoint) && !append(".", 1)) return false;
        return append(digits + 1, end - 1) && exponent(upper ? 'P' : 'p', significand ? power : 0);
    }

    // Use the same exact expansion and ties-to-even rounding as decimal.hpp.
    // Precision selects fractional places for fixed/scientific, significant
    // digits for general. Choose the general notation *after* rounding.
    bool decimal(std::uint64_t significand, int power, char style, int precision, bool upper, bool showpoint) noexcept {
        cx::detail::fp::full digits;
        cx::detail::fp::expand(digits, significand, power - 52);
        const int initial_point = digits.point;
        if (precision < 0) precision = 6;
        bool scientific = style == 'e';
        if (style == 'g') {
            if (precision == 0) precision = 1;
            digits.round(precision);
            scientific = digits.point <= -4 || digits.point > precision;
        } else {
            digits.round(static_cast<long long>(precision) + (scientific ? 1 : digits.point));
        }
        const int point = scientific ? 1 : digits.point;
        const int consumed = point <= 0 ? 0 : point < digits.count ? point : digits.count;
        if (point <= 0) {
            if (!append("0", 1)) return false;
        } else if (!append(digits.text, consumed) || !zeros(point - consumed)) {
            return false;
        }

        std::size_t places = static_cast<std::size_t>(precision);
        if (style == 'g') {
            // Linux libstdc++ uses %#g. If rounding carries the last
            // integer place into scientific notation, it keeps the radix
            // point with no fractional padding (99.999 at 2 -> 1.e+02).
            const bool carried = scientific && initial_point == precision;
            const int keep = showpoint && !carried ? precision : digits.count;
            places = keep > point ? static_cast<std::size_t>(static_cast<long long>(keep) - point) : 0;
        }
        if ((places || showpoint) && !append(".", 1)) return false;
        if (places) {
            const std::size_t leading = point < 0 ? static_cast<std::size_t>(-point) : 0;
            const std::size_t remaining = static_cast<std::size_t>(digits.count - consumed);
            if (leading > places || remaining > places - leading) return false;
            if (!zeros(leading) || !append(digits.text + consumed, remaining) ||
                !zeros(places - leading - remaining)) return false;
        }
        return !scientific || exponent(upper ? 'E' : 'e', digits.point - 1);
    }
};
} // namespace stream_number_detail

// Selected Linux binary64, classic-locale stream insertion. A failed
// conversion leaves the original destination unchanged.
inline bool stream_number(std::string& out, double value, char style, int precision,
                          bool upper, bool showpoint, bool showpos) noexcept {
    static_assert(sizeof(double) == 8 && __FLT_RADIX__ == 2 && __DBL_MANT_DIG__ == 53 && __DBL_MAX_EXP__ == 1024);
    if (style != 'g' && style != 'e' && style != 'f' && style != 'a') return false;
    const auto bits = __builtin_bit_cast(std::uint64_t, value);
    const bool negative = (bits >> 63) != 0;
    const int encoded = static_cast<int>((bits >> 52) & 0x7ff);
    const std::uint64_t fraction = bits & 0xfffffffffffffULL;
    stream_number_detail::text result;
    if ((negative || showpos) && !result.append(negative ? "-" : "+", 1)) return false;
    if (encoded == 0x7ff) {
        const char* word = fraction ? (upper ? "NAN" : "nan") : (upper ? "INF" : "inf");
        if (!result.append(word, 3)) return false;
    } else {
        const std::uint64_t significand = encoded ? fraction | (1ULL << 52) : fraction;
        const int power = (encoded ? encoded : 1) - 1023;
        if (style == 'a') {
            if (!result.hex(significand, power, upper, showpoint)) return false;
        } else if (!result.decimal(significand, power, style, precision, upper, showpoint)) {
            return false;
        }
    }
    out.swap(result.bytes);
    return true;
}
} // namespace cx::rt
