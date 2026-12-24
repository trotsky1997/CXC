// SPDX-License-Identifier: Apache-2.0
#pragma once

/* Prefer the hosted C library's implementation when it is available. */
#if defined(__STDC_HOSTED__) && __STDC_HOSTED__ && defined(__has_include_next)
# if __has_include_next(<stdckdint.h>)
#  include_next <stdckdint.h>
#  define CX_STDCKDINT_FORWARDED 1
# endif
#endif

#ifndef CX_STDCKDINT_FORWARDED

#define __STDC_VERSION_STDCKDINT_H__ 202311L

#ifdef __cplusplus
#include <cx/stdckdint.hpp>
#define ckd_add(result, a, b) (::cx::checked_add((result), (a), (b)))
#define ckd_sub(result, a, b) (::cx::checked_sub((result), (a), (b)))
#define ckd_mul(result, a, b) (::cx::checked_mul((result), (a), (b)))
#elif defined(__GNUC__) || defined(__clang__)
#define ckd_add(result, a, b) __builtin_add_overflow((a), (b), (result))
#define ckd_sub(result, a, b) __builtin_sub_overflow((a), (b), (result))
#define ckd_mul(result, a, b) __builtin_mul_overflow((a), (b), (result))
#else

#include <stdint.h>
#include <stdbool.h>
#include <limits.h>

/* Arithmetic on unsigned magnitudes avoids signed overflow, including at INT_MIN. */
typedef struct {
    uintmax_t value;
    bool negative;
} cx_ckd_magnitude;

static inline cx_ckd_magnitude cx_ckd_signed(intmax_t value)
{
    cx_ckd_magnitude result = { value < 0 ? (uintmax_t)0 - (uintmax_t)value : (uintmax_t)value, value < 0 };
    return result;
}

static inline cx_ckd_magnitude cx_ckd_unsigned(uintmax_t value)
{
    cx_ckd_magnitude result = { value, false };
    return result;
}

#define CX_CKD_VALUE(x) _Generic((x), \
    unsigned char: cx_ckd_unsigned, unsigned short: cx_ckd_unsigned, \
    unsigned int: cx_ckd_unsigned, unsigned long: cx_ckd_unsigned, \
    unsigned long long: cx_ckd_unsigned, default: cx_ckd_signed)(x)

static inline cx_ckd_magnitude cx_ckd_sum(cx_ckd_magnitude a, cx_ckd_magnitude b, bool *exceeded)
{
    cx_ckd_magnitude result;
    if (a.negative == b.negative) {
        result.value = a.value + b.value;
        result.negative = a.negative;
        *exceeded = result.value < a.value;
    } else if (a.value >= b.value) {
        result.value = a.value - b.value;
        result.negative = result.value != 0 && a.negative;
    } else {
        result.value = b.value - a.value;
        result.negative = b.negative;
    }
    return result;
}

static inline bool cx_ckd_finish(cx_ckd_magnitude value, bool exceeded, uintmax_t positive_limit,
                                 uintmax_t negative_limit, uintmax_t *bits)
{
    *bits = value.negative ? (uintmax_t)0 - value.value : value.value;
    return exceeded || value.value > (value.negative ? negative_limit : positive_limit);
}

/* Each destination function converts the low bits even when overflow is reported. */
#define CX_CKD_DEST(name, type, maximum, negative_limit) \
static inline bool cx_ckd_store_##name(type *out, cx_ckd_magnitude value, bool exceeded) \
{ \
    uintmax_t bits; \
    bool overflow = cx_ckd_finish(value, exceeded, (uintmax_t)(maximum), (negative_limit), &bits); \
    *out = (type)bits; \
    return overflow; \
}

CX_CKD_DEST(sc, signed char, SCHAR_MAX, (uintmax_t)0 - (uintmax_t)SCHAR_MIN)
CX_CKD_DEST(uc, unsigned char, UCHAR_MAX, 0)
CX_CKD_DEST(ss, short, SHRT_MAX, (uintmax_t)0 - (uintmax_t)SHRT_MIN)
CX_CKD_DEST(us, unsigned short, USHRT_MAX, 0)
CX_CKD_DEST(si, int, INT_MAX, (uintmax_t)0 - (uintmax_t)INT_MIN)
CX_CKD_DEST(ui, unsigned int, UINT_MAX, 0)
CX_CKD_DEST(sl, long, LONG_MAX, (uintmax_t)0 - (uintmax_t)LONG_MIN)
CX_CKD_DEST(ul, unsigned long, ULONG_MAX, 0)
CX_CKD_DEST(sll, long long, LLONG_MAX, (uintmax_t)0 - (uintmax_t)LLONG_MIN)
CX_CKD_DEST(ull, unsigned long long, ULLONG_MAX, 0)
#undef CX_CKD_DEST

#define CX_CKD_STORE(out, value, exceeded) _Generic(*(out), \
    signed char: cx_ckd_store_sc, unsigned char: cx_ckd_store_uc, \
    short: cx_ckd_store_ss, unsigned short: cx_ckd_store_us, \
    int: cx_ckd_store_si, unsigned int: cx_ckd_store_ui, \
    long: cx_ckd_store_sl, unsigned long: cx_ckd_store_ul, \
    long long: cx_ckd_store_sll, unsigned long long: cx_ckd_store_ull)((out), (value), (exceeded))

static inline cx_ckd_magnitude cx_ckd_add_value(cx_ckd_magnitude a, cx_ckd_magnitude b)
{
    /* Overflow of the magnitude is handled by the operation-specific entry point. */
    bool exceeded = false;
    return cx_ckd_sum(a, b, &exceeded);
}

typedef struct {
    cx_ckd_magnitude value;
    bool exceeded;
} cx_ckd_result;

static inline cx_ckd_result cx_ckd_add_result(cx_ckd_magnitude a, cx_ckd_magnitude b)
{
    cx_ckd_result result;
    result.exceeded = false;
    result.value = cx_ckd_sum(a, b, &result.exceeded);
    return result;
}

static inline cx_ckd_result cx_ckd_sub_result(cx_ckd_magnitude a, cx_ckd_magnitude b)
{
    if (b.value != 0) b.negative = !b.negative;
    return cx_ckd_add_result(a, b);
}

static inline cx_ckd_result cx_ckd_mul_result(cx_ckd_magnitude a, cx_ckd_magnitude b)
{
    cx_ckd_result result;
    result.exceeded = b.value != 0 && a.value > UINTMAX_MAX / b.value;
    result.value.value = a.value * b.value;
    result.value.negative = a.value != 0 && b.value != 0 && a.negative != b.negative;
    return result;
}

/* Select the destination function without evaluating the destination expression. */
#define CX_CKD_APPLY(out, expression) \
    _Generic(*(out), \
    signed char: cx_ckd_store_sc, unsigned char: cx_ckd_store_uc, \
    short: cx_ckd_store_ss, unsigned short: cx_ckd_store_us, \
    int: cx_ckd_store_si, unsigned int: cx_ckd_store_ui, \
    long: cx_ckd_store_sl, unsigned long: cx_ckd_store_ul, \
    long long: cx_ckd_store_sll, unsigned long long: cx_ckd_store_ull)(out, (expression).value, (expression).exceeded)

/* Pass the computed result once, including when operands have side effects. */
#define CX_CKD_RESULT_STORE(name, type) \
static inline bool cx_ckd_result_##name(type *out, cx_ckd_result result) \
{ return cx_ckd_store_##name(out, result.value, result.exceeded); }
CX_CKD_RESULT_STORE(sc, signed char)
CX_CKD_RESULT_STORE(uc, unsigned char)
CX_CKD_RESULT_STORE(ss, short)
CX_CKD_RESULT_STORE(us, unsigned short)
CX_CKD_RESULT_STORE(si, int)
CX_CKD_RESULT_STORE(ui, unsigned int)
CX_CKD_RESULT_STORE(sl, long)
CX_CKD_RESULT_STORE(ul, unsigned long)
CX_CKD_RESULT_STORE(sll, long long)
CX_CKD_RESULT_STORE(ull, unsigned long long)
#undef CX_CKD_RESULT_STORE
#define CX_CKD_RESULT(out) _Generic(*(out), \
    signed char: cx_ckd_result_sc, unsigned char: cx_ckd_result_uc, \
    short: cx_ckd_result_ss, unsigned short: cx_ckd_result_us, \
    int: cx_ckd_result_si, unsigned int: cx_ckd_result_ui, \
    long: cx_ckd_result_sl, unsigned long: cx_ckd_result_ul, \
    long long: cx_ckd_result_sll, unsigned long long: cx_ckd_result_ull)
#define ckd_add(out, a, b) CX_CKD_RESULT(out)((out), cx_ckd_add_result(CX_CKD_VALUE(a), CX_CKD_VALUE(b)))
#define ckd_sub(out, a, b) CX_CKD_RESULT(out)((out), cx_ckd_sub_result(CX_CKD_VALUE(a), CX_CKD_VALUE(b)))
#define ckd_mul(out, a, b) CX_CKD_RESULT(out)((out), cx_ckd_mul_result(CX_CKD_VALUE(a), CX_CKD_VALUE(b)))

#endif
#endif
