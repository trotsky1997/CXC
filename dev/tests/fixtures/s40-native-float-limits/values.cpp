// SPDX-License-Identifier: Apache-2.0
#include <float.h>
#include <cfloat>
#if FLT_RADIX != 2 || FLT_ROUNDS != -1 || FLT_EVAL_METHOD != -1
#error "incorrect selected float policy"
#endif
#if FLT_MANT_DIG != 24 || DBL_MANT_DIG != 53 || LDBL_MANT_DIG != 64 || FLT_DIG != 6 || DBL_DIG != 15 || LDBL_DIG != 18
#error "incorrect selected precision"
#endif
#if FLT_DECIMAL_DIG != 9 || DBL_DECIMAL_DIG != 17 || LDBL_DECIMAL_DIG != 21 || DECIMAL_DIG != 21
#error "incorrect decimal round-trip digits"
#endif
#if FLT_MIN_EXP != -125 || DBL_MIN_EXP != -1021 || LDBL_MIN_EXP != -16381 || FLT_MAX_EXP != 128 || DBL_MAX_EXP != 1024 || LDBL_MAX_EXP != 16384
#error "incorrect binary exponent bounds"
#endif
#if FLT_MIN_10_EXP != -37 || DBL_MIN_10_EXP != -307 || LDBL_MIN_10_EXP != -4931 || FLT_MAX_10_EXP != 38 || DBL_MAX_10_EXP != 308 || LDBL_MAX_10_EXP != 4932
#error "incorrect decimal exponent bounds"
#endif
#if FLT_HAS_SUBNORM != 1 || DBL_HAS_SUBNORM != 1 || LDBL_HAS_SUBNORM != 1
#error "incorrect selected representation subnormal support"
#endif
static_assert(sizeof(FLT_MIN)==sizeof(float) && sizeof(FLT_MIN)==4);
static_assert(sizeof(DBL_MIN)==sizeof(double) && sizeof(DBL_MIN)==8);
static_assert(sizeof(LDBL_MIN)==sizeof(long double) && sizeof(LDBL_MIN)==16);
static_assert(__is_same(decltype(FLT_MIN),float));
static_assert(__is_same(decltype(FLT_MAX),float));
static_assert(__is_same(decltype(FLT_EPSILON),float));
static_assert(__is_same(decltype(FLT_TRUE_MIN),float));
static_assert(__is_same(decltype(DBL_MIN),double));
static_assert(__is_same(decltype(DBL_MAX),double));
static_assert(__is_same(decltype(DBL_EPSILON),double));
static_assert(__is_same(decltype(DBL_TRUE_MIN),double));
static_assert(__is_same(decltype(LDBL_MIN),long double));
static_assert(__is_same(decltype(LDBL_MAX),long double));
static_assert(__is_same(decltype(LDBL_EPSILON),long double));
static_assert(__is_same(decltype(LDBL_TRUE_MIN),long double));
extern "C" {
float cxc_f32_min = FLT_MIN;
float cxc_f32_max = FLT_MAX;
float cxc_f32_epsilon = FLT_EPSILON;
float cxc_f32_true_min = FLT_TRUE_MIN;
double cxc_f64_min = DBL_MIN;
double cxc_f64_max = DBL_MAX;
double cxc_f64_epsilon = DBL_EPSILON;
double cxc_f64_true_min = DBL_TRUE_MIN;
long double cxc_x87_min = LDBL_MIN;
long double cxc_x87_max = LDBL_MAX;
long double cxc_x87_epsilon = LDBL_EPSILON;
long double cxc_x87_true_min = LDBL_TRUE_MIN;
}
