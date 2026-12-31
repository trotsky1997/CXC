// SPDX-License-Identifier: Apache-2.0
#ifndef CXC_MINIMAL_FLOAT_H
#define CXC_MINIMAL_FLOAT_H
/* Selected Native Linux x86-64: binary32/binary64/x87 extended.
 * Fixed representation limits from target predefines. No fenv ABI,
 * rounding control or evaluation-precision guarantee is inferred. */
#if !defined(__linux__) || !defined(__x86_64__) || !defined(__FLT_RADIX__) || !defined(__FLT_MANT_DIG__) || !defined(__DBL_MANT_DIG__) || !defined(__LDBL_MANT_DIG__)
#error "CXC minimal float limits require Native Linux x86-64 floating target predefines"
#endif
#if __FLT_RADIX__ != 2 || __FLT_MANT_DIG__ != 24 || __DBL_MANT_DIG__ != 53 || __LDBL_MANT_DIG__ != 64 || __FLT_MIN_EXP__ != -125 || __FLT_MAX_EXP__ != 128 || __DBL_MIN_EXP__ != -1021 || __DBL_MAX_EXP__ != 1024 || __LDBL_MIN_EXP__ != -16381 || __LDBL_MAX_EXP__ != 16384
#error "CXC minimal float limits require binary32, binary64 and x87 extended"
#endif
#if !defined(__FLT_DIG__) || !defined(__FLT_MIN_10_EXP__) || !defined(__FLT_MAX_10_EXP__) || !defined(__FLT_MIN__)
#error "CXC minimal float limits require complete selected representation predefines"
#endif
#if !defined(__FLT_MAX__) || !defined(__FLT_EPSILON__) || !defined(__FLT_DENORM_MIN__) || !defined(__FLT_HAS_DENORM__)
#error "CXC minimal float limits require complete selected representation predefines"
#endif
#if !defined(__DBL_DIG__) || !defined(__DBL_MIN_10_EXP__) || !defined(__DBL_MAX_10_EXP__) || !defined(__DBL_MIN__)
#error "CXC minimal float limits require complete selected representation predefines"
#endif
#if !defined(__DBL_MAX__) || !defined(__DBL_EPSILON__) || !defined(__DBL_DENORM_MIN__) || !defined(__DBL_HAS_DENORM__)
#error "CXC minimal float limits require complete selected representation predefines"
#endif
#if !defined(__LDBL_DIG__) || !defined(__LDBL_MIN_10_EXP__) || !defined(__LDBL_MAX_10_EXP__) || !defined(__LDBL_MIN__)
#error "CXC minimal float limits require complete selected representation predefines"
#endif
#if !defined(__LDBL_MAX__) || !defined(__LDBL_EPSILON__) || !defined(__LDBL_DENORM_MIN__) || !defined(__LDBL_HAS_DENORM__)
#error "CXC minimal float limits require complete selected representation predefines"
#endif
#define FLT_RADIX __FLT_RADIX__
/* C permits -1 for indeterminable rounding and evaluation method.
 * The selected Native profile does not expose dynamic fenv or a
 * verified global evaluation-precision contract. */
#define FLT_ROUNDS (-1)
#define FLT_EVAL_METHOD (-1)
#define FLT_MANT_DIG __FLT_MANT_DIG__
#define DBL_MANT_DIG __DBL_MANT_DIG__
#define LDBL_MANT_DIG __LDBL_MANT_DIG__
#define FLT_DIG __FLT_DIG__
#define DBL_DIG __DBL_DIG__
#define LDBL_DIG __LDBL_DIG__
/* Round-trip decimal digits = ceil(1 + p*log10(2)), for the
 * guarded significand widths p = 24, 53, 64. */
#define FLT_DECIMAL_DIG 9
#define DBL_DECIMAL_DIG 17
#define LDBL_DECIMAL_DIG 21
#define DECIMAL_DIG LDBL_DECIMAL_DIG
#define FLT_MIN_EXP __FLT_MIN_EXP__
#define DBL_MIN_EXP __DBL_MIN_EXP__
#define LDBL_MIN_EXP __LDBL_MIN_EXP__
#define FLT_MAX_EXP __FLT_MAX_EXP__
#define DBL_MAX_EXP __DBL_MAX_EXP__
#define LDBL_MAX_EXP __LDBL_MAX_EXP__
#define FLT_MIN_10_EXP __FLT_MIN_10_EXP__
#define DBL_MIN_10_EXP __DBL_MIN_10_EXP__
#define LDBL_MIN_10_EXP __LDBL_MIN_10_EXP__
#define FLT_MAX_10_EXP __FLT_MAX_10_EXP__
#define DBL_MAX_10_EXP __DBL_MAX_10_EXP__
#define LDBL_MAX_10_EXP __LDBL_MAX_10_EXP__
#define FLT_MIN __FLT_MIN__
#define DBL_MIN __DBL_MIN__
#define LDBL_MIN __LDBL_MIN__
#define FLT_MAX __FLT_MAX__
#define DBL_MAX __DBL_MAX__
#define LDBL_MAX __LDBL_MAX__
#define FLT_EPSILON __FLT_EPSILON__
#define DBL_EPSILON __DBL_EPSILON__
#define LDBL_EPSILON __LDBL_EPSILON__
#define FLT_TRUE_MIN __FLT_DENORM_MIN__
#define DBL_TRUE_MIN __DBL_DENORM_MIN__
#define LDBL_TRUE_MIN __LDBL_DENORM_MIN__
#define FLT_HAS_SUBNORM __FLT_HAS_DENORM__
#define DBL_HAS_SUBNORM __DBL_HAS_DENORM__
#define LDBL_HAS_SUBNORM __LDBL_HAS_DENORM__
#endif
