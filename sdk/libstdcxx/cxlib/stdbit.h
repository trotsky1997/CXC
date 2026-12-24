// SPDX-License-Identifier: Apache-2.0
#if __STDC_HOSTED__
#include_next <stdbit.h>
#else
#ifndef CXLIB_STDBIT_H
#define CXLIB_STDBIT_H
#define __STDC_VERSION_STDBIT_H__ 202311L
#define __STDC_ENDIAN_LITTLE__ 1234
#define __STDC_ENDIAN_BIG__ 4321
#if defined(_WIN32) || (defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
#define __STDC_ENDIAN_NATIVE__ __STDC_ENDIAN_LITTLE__
#elif defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define __STDC_ENDIAN_NATIVE__ __STDC_ENDIAN_BIG__
#else
#error "target byte order is unavailable"
#endif

#ifdef __cplusplus
#include <cx/stdbit.hpp>
#define CX_STDBIT_DECLARE(T, S) \
static inline unsigned int stdc_leading_zeros_##S(T x) { return (unsigned int)::cx::rt::stdc_leading_zeros(x); } \
static inline unsigned int stdc_leading_ones_##S(T x) { return (unsigned int)::cx::rt::stdc_leading_ones(x); } \
static inline unsigned int stdc_trailing_zeros_##S(T x) { return (unsigned int)::cx::rt::stdc_trailing_zeros(x); } \
static inline unsigned int stdc_trailing_ones_##S(T x) { return (unsigned int)::cx::rt::stdc_trailing_ones(x); } \
static inline unsigned int stdc_first_leading_zero_##S(T x) { return ::cx::rt::stdc_first_leading_zero(x); } \
static inline unsigned int stdc_first_leading_one_##S(T x) { return ::cx::rt::stdc_first_leading_one(x); } \
static inline unsigned int stdc_first_trailing_zero_##S(T x) { return ::cx::rt::stdc_first_trailing_zero(x); } \
static inline unsigned int stdc_first_trailing_one_##S(T x) { return ::cx::rt::stdc_first_trailing_one(x); } \
static inline unsigned int stdc_count_ones_##S(T x) { return (unsigned int)::cx::rt::stdc_count_ones(x); } \
static inline unsigned int stdc_count_zeros_##S(T x) { return (unsigned int)::cx::rt::stdc_count_zeros(x); } \
static inline bool stdc_has_single_bit_##S(T x) { return ::cx::rt::stdc_has_single_bit(x); } \
static inline unsigned int stdc_bit_width_##S(T x) { return (unsigned int)::cx::rt::stdc_bit_width(x); } \
static inline T stdc_bit_floor_##S(T x) { return ::cx::rt::stdc_bit_floor(x); } \
static inline T stdc_bit_ceil_##S(T x) { return ::cx::rt::stdc_bit_ceil(x); }
#else
#define CX_STDBIT_DECLARE(T, S) \
static inline unsigned int stdc_leading_zeros_##S(T x) { unsigned int n = 0; T m = (T)((T)1 << (sizeof(T) * __CHAR_BIT__ - 1)); while (m && !(x & m)) { ++n; m = (T)(m >> 1); } return n; } \
static inline unsigned int stdc_leading_ones_##S(T x) { return stdc_leading_zeros_##S((T)~x); } \
static inline unsigned int stdc_trailing_zeros_##S(T x) { unsigned int n = 0; if (!x) return sizeof(T) * __CHAR_BIT__; while (!(x & (T)1)) { ++n; x = (T)(x >> 1); } return n; } \
static inline unsigned int stdc_trailing_ones_##S(T x) { return stdc_trailing_zeros_##S((T)~x); } \
static inline unsigned int stdc_first_leading_zero_##S(T x) { return x == (T)~(T)0 ? 0 : stdc_leading_ones_##S(x) + 1; } \
static inline unsigned int stdc_first_leading_one_##S(T x) { return x ? stdc_leading_zeros_##S(x) + 1 : 0; } \
static inline unsigned int stdc_first_trailing_zero_##S(T x) { return x == (T)~(T)0 ? 0 : stdc_trailing_ones_##S(x) + 1; } \
static inline unsigned int stdc_first_trailing_one_##S(T x) { return x ? stdc_trailing_zeros_##S(x) + 1 : 0; } \
static inline unsigned int stdc_count_ones_##S(T x) { unsigned int n = 0; while (x) { x = (T)(x & (T)(x - 1)); ++n; } return n; } \
static inline unsigned int stdc_count_zeros_##S(T x) { return sizeof(T) * __CHAR_BIT__ - stdc_count_ones_##S(x); } \
static inline _Bool stdc_has_single_bit_##S(T x) { return x != 0 && (T)(x & (T)(x - 1)) == 0; } \
static inline unsigned int stdc_bit_width_##S(T x) { return sizeof(T) * __CHAR_BIT__ - stdc_leading_zeros_##S(x); } \
static inline T stdc_bit_floor_##S(T x) { if (!x) return (T)0; T p = (T)1; while (x >>= 1) p = (T)(p << 1); return p; } \
static inline T stdc_bit_ceil_##S(T x) { if (x <= (T)1) return (T)1; --x; for (unsigned int s = 1; s < sizeof(T) * __CHAR_BIT__; s <<= 1) x = (T)(x | (T)(x >> s)); return (T)(x + 1); }
#endif

CX_STDBIT_DECLARE(unsigned char, uc)
CX_STDBIT_DECLARE(unsigned short, us)
CX_STDBIT_DECLARE(unsigned int, ui)
CX_STDBIT_DECLARE(unsigned long, ul)
CX_STDBIT_DECLARE(unsigned long long, ull)
#undef CX_STDBIT_DECLARE

#if defined(__cplusplus)
#define stdc_leading_zeros(x) (::cx::rt::stdc_leading_zeros((x)))
#define stdc_leading_ones(x) (::cx::rt::stdc_leading_ones((x)))
#define stdc_trailing_zeros(x) (::cx::rt::stdc_trailing_zeros((x)))
#define stdc_trailing_ones(x) (::cx::rt::stdc_trailing_ones((x)))
#define stdc_first_leading_zero(x) (::cx::rt::stdc_first_leading_zero((x)))
#define stdc_first_leading_one(x) (::cx::rt::stdc_first_leading_one((x)))
#define stdc_first_trailing_zero(x) (::cx::rt::stdc_first_trailing_zero((x)))
#define stdc_first_trailing_one(x) (::cx::rt::stdc_first_trailing_one((x)))
#define stdc_count_ones(x) (::cx::rt::stdc_count_ones((x)))
#define stdc_count_zeros(x) (::cx::rt::stdc_count_zeros((x)))
#define stdc_has_single_bit(x) (::cx::rt::stdc_has_single_bit((x)))
#define stdc_bit_width(x) (::cx::rt::stdc_bit_width((x)))
#define stdc_bit_floor(x) (::cx::rt::stdc_bit_floor((x)))
#define stdc_bit_ceil(x) (::cx::rt::stdc_bit_ceil((x)))
#else
#define stdc_leading_zeros(x) _Generic((x), unsigned char: stdc_leading_zeros_uc, unsigned short: stdc_leading_zeros_us, unsigned int: stdc_leading_zeros_ui, unsigned long: stdc_leading_zeros_ul, unsigned long long: stdc_leading_zeros_ull)(x)
#define stdc_leading_ones(x) _Generic((x), unsigned char: stdc_leading_ones_uc, unsigned short: stdc_leading_ones_us, unsigned int: stdc_leading_ones_ui, unsigned long: stdc_leading_ones_ul, unsigned long long: stdc_leading_ones_ull)(x)
#define stdc_trailing_zeros(x) _Generic((x), unsigned char: stdc_trailing_zeros_uc, unsigned short: stdc_trailing_zeros_us, unsigned int: stdc_trailing_zeros_ui, unsigned long: stdc_trailing_zeros_ul, unsigned long long: stdc_trailing_zeros_ull)(x)
#define stdc_trailing_ones(x) _Generic((x), unsigned char: stdc_trailing_ones_uc, unsigned short: stdc_trailing_ones_us, unsigned int: stdc_trailing_ones_ui, unsigned long: stdc_trailing_ones_ul, unsigned long long: stdc_trailing_ones_ull)(x)
#define stdc_first_leading_zero(x) _Generic((x), unsigned char: stdc_first_leading_zero_uc, unsigned short: stdc_first_leading_zero_us, unsigned int: stdc_first_leading_zero_ui, unsigned long: stdc_first_leading_zero_ul, unsigned long long: stdc_first_leading_zero_ull)(x)
#define stdc_first_leading_one(x) _Generic((x), unsigned char: stdc_first_leading_one_uc, unsigned short: stdc_first_leading_one_us, unsigned int: stdc_first_leading_one_ui, unsigned long: stdc_first_leading_one_ul, unsigned long long: stdc_first_leading_one_ull)(x)
#define stdc_first_trailing_zero(x) _Generic((x), unsigned char: stdc_first_trailing_zero_uc, unsigned short: stdc_first_trailing_zero_us, unsigned int: stdc_first_trailing_zero_ui, unsigned long: stdc_first_trailing_zero_ul, unsigned long long: stdc_first_trailing_zero_ull)(x)
#define stdc_first_trailing_one(x) _Generic((x), unsigned char: stdc_first_trailing_one_uc, unsigned short: stdc_first_trailing_one_us, unsigned int: stdc_first_trailing_one_ui, unsigned long: stdc_first_trailing_one_ul, unsigned long long: stdc_first_trailing_one_ull)(x)
#define stdc_count_ones(x) _Generic((x), unsigned char: stdc_count_ones_uc, unsigned short: stdc_count_ones_us, unsigned int: stdc_count_ones_ui, unsigned long: stdc_count_ones_ul, unsigned long long: stdc_count_ones_ull)(x)
#define stdc_count_zeros(x) _Generic((x), unsigned char: stdc_count_zeros_uc, unsigned short: stdc_count_zeros_us, unsigned int: stdc_count_zeros_ui, unsigned long: stdc_count_zeros_ul, unsigned long long: stdc_count_zeros_ull)(x)
#define stdc_has_single_bit(x) _Generic((x), unsigned char: stdc_has_single_bit_uc, unsigned short: stdc_has_single_bit_us, unsigned int: stdc_has_single_bit_ui, unsigned long: stdc_has_single_bit_ul, unsigned long long: stdc_has_single_bit_ull)(x)
#define stdc_bit_width(x) _Generic((x), unsigned char: stdc_bit_width_uc, unsigned short: stdc_bit_width_us, unsigned int: stdc_bit_width_ui, unsigned long: stdc_bit_width_ul, unsigned long long: stdc_bit_width_ull)(x)
#define stdc_bit_floor(x) _Generic((x), unsigned char: stdc_bit_floor_uc, unsigned short: stdc_bit_floor_us, unsigned int: stdc_bit_floor_ui, unsigned long: stdc_bit_floor_ul, unsigned long long: stdc_bit_floor_ull)(x)
#define stdc_bit_ceil(x) _Generic((x), unsigned char: stdc_bit_ceil_uc, unsigned short: stdc_bit_ceil_us, unsigned int: stdc_bit_ceil_ui, unsigned long: stdc_bit_ceil_ul, unsigned long long: stdc_bit_ceil_ull)(x)
#endif

#endif
#endif
