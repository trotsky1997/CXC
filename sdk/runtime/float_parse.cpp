// SPDX-License-Identifier: Apache-2.0
#include "cx/float_parse.hpp"
#include "cx/math_binary.hpp"
#include "cx/errno.hpp"

namespace {
using namespace cx::detail::math;
// Fixed exact integer independent of input length. Binary32/64 retain the
// original 128-limb capacity. The x87 policy below proves a separate bound.
template<unsigned Capacity> struct natural {
    u32 data[Capacity]{};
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
            if (used == Capacity) return false;
            data[used++] = u32(carry);
        }
        return true;
    }
    bool left(unsigned shift) noexcept {
        const unsigned words = shift / 32;
        if (words > Capacity - used) return false;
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
// Binary32/64 preserve their existing representation, rounding and range errors.
template<class T> struct parse_format {
    using mantissa = bits_t<T>;
    static constexpr unsigned capacity = 128;
    static constexpr unsigned decimal_keep = 810;
    static constexpr int upper = sizeof(T) == 4 ? 38 : 308;
    static constexpr int lower = sizeof(T) == 4 ? -46 : -324;
    static constexpr unsigned fraction = binary<T>::fraction;
    static constexpr int bias = binary<T>::bias;
    static T zero(bool negative) noexcept { return from_bits<T>(negative ? sign<T> : 0); }
    static T inf(bool negative) noexcept { return from_bits<T>((negative ? sign<T> : 0) | infinity<T>); }
    static T nan(bool negative) noexcept { return quiet_nan<T>(negative ? sign<T> : 0); }
    static T finish(mantissa m, int exponent, int lowest, bool negative, bool round_up) noexcept {
        if (round_up) ++m;
        const mantissa encoded = (mantissa(exponent - lowest) << fraction) + m;
        if (encoded >= infinity<T>) {
            *cx_errno_location() = CX_ERANGE;
            return inf(negative);
        }
        if (encoded < hidden<T>) *cx_errno_location() = CX_ERANGE;
        return from_bits<T>(encoded | (negative ? sign<T> : 0));
    }
};

#if defined(__linux__) && defined(__x86_64__) && __LDBL_MANT_DIG__ == 64 && __LDBL_MAX_EXP__ == 16384
// Linux x86-64 is little endian; x87 stores ten meaningful bytes in a
// sixteen-byte long double object, not binary64.
static_assert(sizeof(long double) == 16 && __FLT_RADIX__ == 2);
long double x87_value(u64 significand, unsigned short sign_exponent) noexcept {
    unsigned char bytes[16]{};
    for (unsigned i = 0; i < 8; ++i)
        bytes[i] = static_cast<unsigned char>(significand >> (i * 8));
    bytes[8] = static_cast<unsigned char>(sign_exponent);
    bytes[9] = static_cast<unsigned char>(sign_exponent >> 8);
    long double result;
    __builtin_memcpy(&result, bytes, sizeof result);
    return result;
}
template<> struct parse_format<long double> {
    using mantissa = u64;
    // x87 midpoint m*2^q, m < 2^65, q >= -16446, has <=11515
    // terminating decimal significant digits; retain 11520 plus sticky.
    // For decimal top in [-4952,4932], power >= -16471; numerator
    // width <=38270 and denominator width <38247. Alignment/quotient
    // doubling need at most two more bits, covered by 40960 bits.
    static constexpr unsigned capacity = 1280;
    static constexpr unsigned decimal_keep = 11520;
    static constexpr int upper = 4932;
    static constexpr int lower = -4952;
    static constexpr unsigned fraction = 63;
    static constexpr int bias = 16383;
    static long double pack(u64 m, unsigned field, bool negative) noexcept {
        return x87_value(m, static_cast<unsigned short>(field | (negative ? 0x8000u : 0u)));
    }
    static long double zero(bool negative) noexcept { return pack(0, 0, negative); }
    static long double inf(bool negative) noexcept { return pack(0x8000000000000000ull, 0x7fff, negative); }
    static long double nan(bool negative) noexcept { return pack(0xc000000000000000ull, 0x7fff, negative); }
    static long double finish(u64 m, int exponent, int lowest, bool negative, bool round_up) noexcept {
        // Unlike hidden-bit formats, 64 significant bits fill the word.
        if (round_up) {
            if (m == 0xffffffffffffffffull) {
                m = 0x8000000000000000ull;
                ++exponent;
            } else ++m;
        }
        if (exponent > bias) {
            *cx_errno_location() = CX_ERANGE;
            return inf(negative);
        }
        // Subnormal rounding into the integer bit creates min normal.
        unsigned field = 0;
        if (m & 0x8000000000000000ull)
            field = static_cast<unsigned>(exponent - lowest + 1);
        else
            *cx_errno_location() = CX_ERANGE;
        return pack(m, field, negative);
    }
};
#endif

// Unexpected x87 capacity failures contradict the proven bound:
// fail closed rather than approximate. Compile-time policy keeps old
// binary32/64 growth calls unchanged (no per-digit check helper call).
template<class T> T range_value(bool negative, bool overflow) noexcept {
    *cx_errno_location() = CX_ERANGE;
    return overflow ? parse_format<T>::inf(negative) : parse_format<T>::zero(negative);
}
template<class T, unsigned Capacity> T from_ratio(natural<Capacity>& numerator, int power, bool hexadecimal,
                                                  bool negative, bool sticky) noexcept {
    using F = parse_format<T>;
    using U = typename F::mantissa;
    natural<Capacity> denominator(1);
    if (!hexadecimal) {
        if (power > 0) {
            if (!numerator.power5(unsigned(power))) {
                if constexpr (F::capacity != 128) __builtin_trap();
                return range_value<T>(negative, true);
            }
        } else if (!denominator.power5(unsigned(-power))) {
            if constexpr (F::capacity != 128) __builtin_trap();
            return range_value<T>(negative, false);
        }
    }
    int ratio = numerator.width() - denominator.width();
    if (ratio < 0) {
        if (!numerator.left(unsigned(-ratio))) {
            if constexpr (F::capacity != 128) __builtin_trap();
            return range_value<T>(negative, true);
        }
    } else if (!denominator.left(unsigned(ratio))) {
        if constexpr (F::capacity != 128) __builtin_trap();
        return range_value<T>(negative, false);
    }
    if (numerator.compare(denominator) < 0) {
        if constexpr (F::capacity != 128) {
            if (!numerator.left(1)) __builtin_trap();
        } else numerator.left(1);
        --ratio;
    }
    int exponent = power + ratio;
    constexpr int lowest = 1 - F::bias;
    if (exponent > F::bias) return range_value<T>(negative, true);
    if (exponent < lowest - int(F::fraction) - 1) return range_value<T>(negative, false);
    int count = int(F::fraction) + 1;
    if (exponent < lowest) { count -= lowest - exponent; exponent = lowest; }
    U mantissa = 0;
    for (int i = 0; i < count; ++i) {
        mantissa <<= 1;
        if (numerator.compare(denominator) >= 0) {
            ++mantissa;
            numerator.subtract(denominator);
        }
        if constexpr (F::capacity != 128) {
            if (!numerator.left(1)) __builtin_trap();
        } else numerator.left(1);
    }
    const int midpoint = numerator.compare(denominator);
    const bool round_up = midpoint > 0 || (midpoint == 0 && (sticky || (mantissa & 1)));
    return F::finish(mantissa, exponent, lowest, negative, round_up);
}
template<class T> T parse(const char* text, char** end) noexcept {
    using F = parse_format<T>;
    if (end) *end = const_cast<char*>(text);
    if (!text) { *cx_errno_location() = CX_EINVAL; return T(0); }
    const char* p = text;
    while (space(*p)) ++p;
    bool negative = *p == '-';
    if (*p == '+' || *p == '-') ++p;
    if (word(p, "inf")) {
        word(p, "inity");
        if (end) *end = const_cast<char*>(p);
        return F::inf(negative);
    }
    if (word(p, "nan")) {
        if (*p == '(') {
            const char* q = p + 1;
            while (digit(*q) < 36 || *q == '_') ++q;
            if (*q == ')') p = q + 1;
        }
        if (end) *end = const_cast<char*>(p);
        return F::nan(negative);
    }
    bool hexadecimal = false;
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X') &&
        (digit(p[2]) < 16 || (p[2] == '.' && digit(p[3]) < 16))) {
        hexadecimal = true;
        p += 2;
    }
    const unsigned base = hexadecimal ? 16 : 10;
    const unsigned keep = hexadecimal ? 128 : F::decimal_keep;
    constexpr long long ceiling = 1LL << 40;
    long long scale = 0;
    bool dot = false, any = false, sticky = false;
    unsigned significant = 0;
    natural<F::capacity> value;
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
            if (d || significant) {
                if constexpr (F::capacity != 128) {
                    if (!value.multiply(base, d)) __builtin_trap();
                } else value.multiply(base, d);
                ++significant;
            }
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
    if (!significant) return F::zero(negative);
    const long long power = scale * (hexadecimal ? 4 : 1) + exponent;
    // Coarse bounds keep all following exact ratios within fixed limb storage.
    const long long top = power + (hexadecimal ? value.width() : int(significant)) - 1;
    if (top > (hexadecimal ? F::bias : F::upper))
        return range_value<T>(negative, true);
    if (top < (hexadecimal ? (1 - F::bias - int(F::fraction) - 1)
                           : F::lower))
        return range_value<T>(negative, false);
    return from_ratio<T>(value, int(power), hexadecimal, negative, sticky);
}
}
extern "C" float strtof(const char* text, char** end) noexcept { return parse<float>(text, end); }
extern "C" double strtod(const char* text, char** end) noexcept { return parse<double>(text, end); }
extern "C" double atof(const char* text) noexcept { return parse<double>(text, nullptr); }
#if defined(__linux__) && defined(__x86_64__) && __LDBL_MANT_DIG__ == 64 && __LDBL_MAX_EXP__ == 16384
extern "C" long double strtold(const char* text, char** end) noexcept { return parse<long double>(text, end); }
#endif
