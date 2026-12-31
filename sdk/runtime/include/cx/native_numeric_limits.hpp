// SPDX-License-Identifier: Apache-2.0
#pragma once
// Explicit Linux x86-64 Native fundamental numeric limits. Unsupported
// types are incomplete, not a fallback pretending arbitrary T is supported.
static_assert(sizeof(char)==1 && sizeof(short)==2 && sizeof(int)==4 &&
              sizeof(long)==8 && sizeof(long long)==8);
static_assert(sizeof(float)==4 && sizeof(double)==8 && sizeof(long double)==16);
static_assert(__FLT_RADIX__==2 && __FLT_MANT_DIG__==24 &&
              __DBL_MANT_DIG__==53 && __LDBL_MANT_DIG__==64);

namespace std {
template<class T> class numeric_limits;

#define CX_NATIVE_INTEGER_LIMITS(T, LO, HI, BITS, DEC, SIGN, MOD) \
template<> class numeric_limits<T> { \
public: \
    static constexpr bool is_specialized=true, is_signed=SIGN, is_integer=true, is_exact=true; \
    static constexpr bool is_bounded=true, is_modulo=MOD, is_iec559=false; \
    static constexpr bool has_infinity=false, has_quiet_NaN=false, has_signaling_NaN=false; \
    static constexpr int radix=2, digits=BITS, digits10=DEC, max_digits10=0; \
    static constexpr T min() noexcept { return static_cast<T>(LO); } \
    static constexpr T max() noexcept { return static_cast<T>(HI); } \
    static constexpr T lowest() noexcept { return min(); } \
};
CX_NATIVE_INTEGER_LIMITS(bool, false, true, 1, 0, false, false)
CX_NATIVE_INTEGER_LIMITS(signed char, -__SCHAR_MAX__-1, __SCHAR_MAX__, 7, 2, true, false)
CX_NATIVE_INTEGER_LIMITS(unsigned char, 0, 255u, 8, 2, false, true)
#if defined(__CHAR_UNSIGNED__)
CX_NATIVE_INTEGER_LIMITS(char, 0, 255u, 8, 2, false, true)
#else
CX_NATIVE_INTEGER_LIMITS(char, -__SCHAR_MAX__-1, __SCHAR_MAX__, 7, 2, true, false)
#endif
CX_NATIVE_INTEGER_LIMITS(short, -__SHRT_MAX__-1, __SHRT_MAX__, 15, 4, true, false)
CX_NATIVE_INTEGER_LIMITS(unsigned short, 0, 65535u, 16, 4, false, true)
CX_NATIVE_INTEGER_LIMITS(int, -__INT_MAX__-1, __INT_MAX__, 31, 9, true, false)
CX_NATIVE_INTEGER_LIMITS(unsigned int, 0, 4294967295u, 32, 9, false, true)
CX_NATIVE_INTEGER_LIMITS(long, -__LONG_MAX__-1L, __LONG_MAX__, 63, 18, true, false)
CX_NATIVE_INTEGER_LIMITS(unsigned long, 0ul, 18446744073709551615ul, 64, 19, false, true)
CX_NATIVE_INTEGER_LIMITS(long long, -__LONG_LONG_MAX__-1LL, __LONG_LONG_MAX__, 63, 18, true, false)
CX_NATIVE_INTEGER_LIMITS(unsigned long long, 0ull, 18446744073709551615ull, 64, 19, false, true)
#undef CX_NATIVE_INTEGER_LIMITS

#define CX_NATIVE_FLOAT_LIMITS(T, P, DEC, INF, QNAN, SNAN) \
template<> class numeric_limits<T> { \
public: \
    static constexpr bool is_specialized=true, is_signed=true, is_integer=false, is_exact=false; \
    static constexpr bool is_bounded=true, is_modulo=false, is_iec559=true; \
    static constexpr bool has_infinity=true, has_quiet_NaN=true, has_signaling_NaN=true; \
    static constexpr int radix=__FLT_RADIX__, digits=__##P##_MANT_DIG__, digits10=__##P##_DIG__, max_digits10=DEC; \
    static constexpr int min_exponent=__##P##_MIN_EXP__, max_exponent=__##P##_MAX_EXP__; \
    static constexpr int min_exponent10=__##P##_MIN_10_EXP__, max_exponent10=__##P##_MAX_10_EXP__; \
    static constexpr T min() noexcept { return __##P##_MIN__; } \
    static constexpr T max() noexcept { return __##P##_MAX__; } \
    static constexpr T lowest() noexcept { return -max(); } \
    static constexpr T epsilon() noexcept { return __##P##_EPSILON__; } \
    static constexpr T denorm_min() noexcept { return __##P##_DENORM_MIN__; } \
    static constexpr T infinity() noexcept { return INF(); } \
    static constexpr T quiet_NaN() noexcept { return QNAN(""); } \
    static constexpr T signaling_NaN() noexcept { return SNAN(""); } \
};
CX_NATIVE_FLOAT_LIMITS(float, FLT, 9, __builtin_huge_valf, __builtin_nanf, __builtin_nansf)
CX_NATIVE_FLOAT_LIMITS(double, DBL, 17, __builtin_huge_val, __builtin_nan, __builtin_nans)
CX_NATIVE_FLOAT_LIMITS(long double, LDBL, 21, __builtin_huge_vall, __builtin_nanl, __builtin_nansl)
#undef CX_NATIVE_FLOAT_LIMITS
}
