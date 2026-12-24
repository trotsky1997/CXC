// SPDX-License-Identifier: Apache-2.0
#include "cx/float_parse.hpp"
#include "cx/math_binary.hpp"
#include "cx/errno.hpp"

namespace {
using namespace cx::detail::math;
// A fixed exact integer, independent of input length. Binary64 rounding
// boundaries require fewer than 810 significant decimal digits; further input
// contributes a sticky bit. 128 limbs also cover the largest 5^power ratio.
struct natural {
    u32 data[128]{};
    unsigned used = 1;
    explicit natural(u32 value = 0) noexcept { data[0] = value; }
    int width() const noexcept {
        u32 top = data[used - 1];
        int count = 0;
        while (top) { ++count; top >>= 1; }
        return int((used - 1) * 32) + count;
    }
    int compare(const natural& other) const noexcept {
        if (used != other.used) return used < other.used ? -1 : 1;
        for (unsigned i = used; i--;)
            if (data[i] != other.data[i]) return data[i] < other.data[i] ? -1 : 1;
        return 0;
    }
    void subtract(const natural& other) noexcept {
        u64 borrow = 0;
        for (unsigned i = 0; i < used; ++i) {
            const u64 a = data[i], b = (i < other.used ? other.data[i] : 0u) + borrow;
            data[i] = u32(a - b);
            borrow = a < b;
        }
        while (used > 1 && !data[used - 1]) --used;
    }
    bool multiply(u32 factor, u32 extra = 0) noexcept {
        u64 carry = extra;
        for (unsigned i = 0; i < used; ++i) {
            carry += u64(data[i]) * factor;
            data[i] = u32(carry);
            carry >>= 32;
        }
        if (carry) {
            if (used == 128) return false;
            data[used++] = u32(carry);
        }
        return true;
    }
    bool left(unsigned shift) noexcept {
        const unsigned words = shift / 32;
        if (used + words > 128) return false;
        if (words) {
            for (unsigned i = used; i--;) data[i + words] = data[i];
            for (unsigned i = 0; i < words; ++i) data[i] = 0;
            used += words;
        }
        return shift % 32 ? multiply(u32(1) << (shift % 32)) : true;
    }
    bool power5(unsigned count) noexcept {
        while (count >= 13) {
            if (!multiply(1220703125u)) return false;
            count -= 13;
        }
        u32 factor = 1;
        while (count--) factor *= 5;
        return multiply(factor);
    }
};
bool space(char c) noexcept { return c == ' ' || (c >= '\t' && c <= '\r'); }
bool letter(char c, char lower) noexcept { return c == lower || c == lower - ('a' - 'A'); }
unsigned digit(char c) noexcept {
    if (c >= '0' && c <= '9') return unsigned(c - '0');
    if (c >= 'a' && c <= 'z') return unsigned(c - 'a') + 10;
    if (c >= 'A' && c <= 'Z') return unsigned(c - 'A') + 10;
    return 36;
}
bool word(const char*& p, const char* text) noexcept {
    const char* q = p;
    for (; *text; ++text, ++q) if (!letter(*q, *text)) return false;
    p = q;
    return true;
}
template<class T> T range_value(bool negative, bool overflow) noexcept {
    *cx_errno_location() = CX_ERANGE;
    return from_bits<T>((negative ? sign<T> : 0) | (overflow ? infinity<T> : 0));
}
template<class T> T from_ratio(natural& numerator, int power, bool hexadecimal,
                               bool negative, bool sticky) noexcept {
    using U = bits_t<T>;
    natural denominator(1);
    if (!hexadecimal) {
        if (power > 0) {
            if (!numerator.power5(unsigned(power))) return range_value<T>(negative, true);
        } else if (!denominator.power5(unsigned(-power))) return range_value<T>(negative, false);
    }
    int ratio = numerator.width() - denominator.width();
    if (ratio < 0) {
        if (!numerator.left(unsigned(-ratio))) return range_value<T>(negative, true);
    } else if (!denominator.left(unsigned(ratio))) return range_value<T>(negative, false);
    if (numerator.compare(denominator) < 0) { numerator.left(1); --ratio; }
    int exponent = power + ratio;
    constexpr int lowest = 1 - binary<T>::bias;
    if (exponent > binary<T>::bias) return range_value<T>(negative, true);
    if (exponent < lowest - int(binary<T>::fraction) - 1) return range_value<T>(negative, false);
    int count = int(binary<T>::fraction) + 1;
    if (exponent < lowest) { count -= lowest - exponent; exponent = lowest; }
    U mantissa = 0;
    for (int i = 0; i < count; ++i) {
        mantissa <<= 1;
        if (numerator.compare(denominator) >= 0) {
            ++mantissa;
            numerator.subtract(denominator);
        }
        numerator.left(1);
    }
    const int midpoint = numerator.compare(denominator);
    if (midpoint > 0 || (midpoint == 0 && (sticky || (mantissa & 1)))) ++mantissa;
    const U encoded = (U(exponent - lowest) << binary<T>::fraction) + mantissa;
    if (encoded >= infinity<T>) return range_value<T>(negative, true);
    if (encoded < hidden<T>) *cx_errno_location() = CX_ERANGE;
    return from_bits<T>(encoded | (negative ? sign<T> : 0));
}
template<class T> T parse(const char* text, char** end) noexcept {
    if (end) *end = const_cast<char*>(text);
    if (!text) { *cx_errno_location() = CX_EINVAL; return T(0); }
    const char* p = text;
    while (space(*p)) ++p;
    bool negative = *p == '-';
    if (*p == '+' || *p == '-') ++p;
    if (word(p, "inf")) {
        word(p, "inity");
        if (end) *end = const_cast<char*>(p);
        return from_bits<T>((negative ? sign<T> : 0) | infinity<T>);
    }
    if (word(p, "nan")) {
        if (*p == '(') {
            const char* q = p + 1;
            while (digit(*q) < 36 || *q == '_') ++q;
            if (*q == ')') p = q + 1;
        }
        if (end) *end = const_cast<char*>(p);
        return quiet_nan<T>(negative ? sign<T> : 0);
    }
    bool hexadecimal = false;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X') &&
        (digit(p[2]) < 16 || (p[2] == '.' && digit(p[3]) < 16))) {
        hexadecimal = true;
        p += 2;
    }
    const unsigned base = hexadecimal ? 16 : 10;
    const unsigned keep = hexadecimal ? 128 : 810;
    constexpr long long ceiling = 1LL << 40;
    long long scale = 0;
    bool dot = false, any = false, sticky = false;
    unsigned significant = 0;
    natural value;
    while (*p) {
        if (*p == '.' && !dot) { dot = true; ++p; continue; }
        const unsigned d = digit(*p);
        if (d >= base) break;
        any = true;
        if (significant == keep) {
            if (!dot && scale < ceiling) ++scale;
            sticky |= d != 0;
        } else {
            if (dot && scale > -ceiling) --scale;
            if (d || significant) { value.multiply(base, d); ++significant; }
        }
        ++p;
    }
    if (!any) return T(0);
    long long exponent = 0;
    if (letter(*p, hexadecimal ? 'p' : 'e')) {
        const char* q = p + 1;
        const bool minus = *q == '-';
        if (*q == '+' || *q == '-') ++q;
        const char* first_digit = q;
        while (*q >= '0' && *q <= '9') {
            if (exponent < ceiling) exponent = exponent * 10 + (*q - '0');
            ++q;
        }
        if (q != first_digit) { p = q; if (minus) exponent = -exponent; }
        else exponent = 0;
    }
    if (end) *end = const_cast<char*>(p);
    if (!significant) return from_bits<T>(negative ? sign<T> : 0);
    const long long power = scale * (hexadecimal ? 4 : 1) + exponent;
    // Coarse bounds keep all following exact ratios within fixed limb storage.
    const long long top = power + (hexadecimal ? value.width() : int(significant)) - 1;
    if (top > (hexadecimal ? binary<T>::bias : (sizeof(T) == 4 ? 38 : 308)))
        return range_value<T>(negative, true);
    if (top < (hexadecimal ? (1 - binary<T>::bias - int(binary<T>::fraction) - 1)
                           : (sizeof(T) == 4 ? -46 : -324)))
        return range_value<T>(negative, false);
    return from_ratio<T>(value, int(power), hexadecimal, negative, sticky);
}
}
extern "C" float strtof(const char* text, char** end) noexcept { return parse<float>(text, end); }
extern "C" double strtod(const char* text, char** end) noexcept { return parse<double>(text, end); }
extern "C" double atof(const char* text) noexcept { return parse<double>(text, nullptr); }
