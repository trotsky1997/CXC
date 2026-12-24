// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "stdio.hpp"
#include "integer_format.hpp"

// Stream formatting uses the same integer/string profile as snprintf and
// permits at most this many output bytes in one formatting operation.
inline constexpr __SIZE_TYPE__ cx_stdio_format_limit = 1024 * 1024;
extern "C" int vfprintf(FILE*, const char*, __builtin_va_list);
extern "C" int fprintf(FILE*, const char*, ...);
extern "C" int vprintf(const char*, __builtin_va_list);
extern "C" int printf(const char*, ...);
namespace std
{
using ::vfprintf, ::fprintf, ::vprintf, ::printf;
}
