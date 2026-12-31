// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__ || !defined(__linux__) || !defined(__x86_64__)
#error "selected Native stdarg requires Linux x86-64"
#endif
typedef __builtin_va_list va_list;
#define va_start(list,last) __builtin_va_start(list,last)
#define va_end(list) __builtin_va_end(list)
#define va_copy(dest,src) __builtin_va_copy(dest,src)
#define va_arg(list,type) __builtin_va_arg(list,type)
