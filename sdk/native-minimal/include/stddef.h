// SPDX-License-Identifier: Apache-2.0
#ifndef CXC_MINIMAL_STDDEF_H
#define CXC_MINIMAL_STDDEF_H
#include <limits.h>
#if !defined(__SIZE_TYPE__) || !defined(__PTRDIFF_TYPE__) || __LONG_MAX__ != 9223372036854775807L
#error "CXC minimal stddef requires the Native Linux x86-64 LP64 object model"
#endif
typedef __SIZE_TYPE__ size_t;
typedef __PTRDIFF_TYPE__ ptrdiff_t;
/* Native x86-64's x87 long double supplies 16-byte fundamental
 * alignment. This is the minimal SDK's own type identity. */
typedef long double max_align_t;
#ifndef __cplusplus
typedef int wchar_t;
#define NULL ((void *)0)
#else
#define NULL 0
#endif
#define offsetof(type, member) __builtin_offsetof(type, member)
#endif
