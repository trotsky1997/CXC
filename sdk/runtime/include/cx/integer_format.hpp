// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/integer_format.hpp requires --runtime=freestanding"
#endif

// Integer/string-only standalone printf profile. Unsupported conversions,
// including floating point and %n, return -1 and set the runtime errno.
extern "C" int vsnprintf(char*, __SIZE_TYPE__, const char*, __builtin_va_list) noexcept;
extern "C" int snprintf(char*, __SIZE_TYPE__, const char*, ...) noexcept;
namespace std
{
using va_list = __builtin_va_list;
using ::vsnprintf, ::snprintf;
}
