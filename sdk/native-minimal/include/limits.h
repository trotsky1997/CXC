// SPDX-License-Identifier: Apache-2.0
#ifndef CXC_MINIMAL_LIMITS_H
#define CXC_MINIMAL_LIMITS_H
/* Standalone Native Linux x86-64 integer limits. The compiler supplies
 * the signed maxima from its target fundamental-type model. */
#if !defined(__x86_64__) || !defined(__linux__) || !defined(__CHAR_BIT__) || __CHAR_BIT__ != 8 || !defined(__SHRT_MAX__) || !defined(__INT_MAX__) || !defined(__LONG_MAX__) || !defined(__LONG_LONG_MAX__) || !defined(__SCHAR_MAX__)
#error "CXC minimal limits require the Native Linux x86-64 integer model"
#endif
#if __SCHAR_MAX__ != 127 || __SHRT_MAX__ != 32767 || __INT_MAX__ != 2147483647 || __LONG_MAX__ != 9223372036854775807L || __LONG_LONG_MAX__ != 9223372036854775807LL
#error "CXC minimal limits target widths do not match LP64"
#endif
#define CHAR_BIT __CHAR_BIT__
#define SCHAR_MAX __SCHAR_MAX__
#define SCHAR_MIN (-SCHAR_MAX - 1)
#define UCHAR_MAX (SCHAR_MAX * 2 + 1)
#ifdef __CHAR_UNSIGNED__
#define CHAR_MIN 0
#define CHAR_MAX UCHAR_MAX
#else
#define CHAR_MIN SCHAR_MIN
#define CHAR_MAX SCHAR_MAX
#endif
#define SHRT_MAX __SHRT_MAX__
#define SHRT_MIN (-SHRT_MAX - 1)
#define USHRT_MAX (SHRT_MAX * 2 + 1)
#define INT_MAX __INT_MAX__
#define INT_MIN (-INT_MAX - 1)
#define UINT_MAX (INT_MAX * 2U + 1U)
#define LONG_MAX __LONG_MAX__
#define LONG_MIN (-LONG_MAX - 1L)
#define ULONG_MAX (LONG_MAX * 2UL + 1UL)
#define LLONG_MAX __LONG_LONG_MAX__
#define LLONG_MIN (-LLONG_MAX - 1LL)
#define ULLONG_MAX (LLONG_MAX * 2ULL + 1ULL)
#if (defined(__STDC_VERSION__) && __STDC_VERSION__ >= 202311L) || (defined(__cplusplus) && __cplusplus >= 202400L)
#define BOOL_WIDTH 1
#define CHAR_WIDTH CHAR_BIT
#define SCHAR_WIDTH CHAR_BIT
#define UCHAR_WIDTH CHAR_BIT
#define SHRT_WIDTH 16
#define USHRT_WIDTH 16
#define INT_WIDTH 32
#define UINT_WIDTH 32
#define LONG_WIDTH 64
#define ULONG_WIDTH 64
#define LLONG_WIDTH 64
#define ULLONG_WIDTH 64
#endif
#endif
