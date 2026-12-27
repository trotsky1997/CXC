// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native freestanding cstdlib requires -ffreestanding"
#endif
// Actual selected resource/integer/binary32+64 and guarded x87 conversion/POSIX
// temporary directory surface. No hosted include_next, termination/startup,
// environment, locale switching, or other long double ABI claims.
// The existing implementation's private cstdlib.hpp also declares a
// nonselected cxcrt C++ helper. Publish only actual selected exports.
#include "float_parse.hpp"
namespace std {using ::strtof,::strtod,::atof;}
#if defined(__linux__) && defined(__x86_64__) && __LDBL_MANT_DIG__ == 64 && __LDBL_MAX_EXP__ == 16384
namespace std {using ::strtold;}
#endif
extern "C" long strtol(const char*, char**, int) noexcept;
extern "C" unsigned long strtoul(const char*, char**, int) noexcept;
extern "C" long long strtoll(const char*, char**, int) noexcept;
extern "C" unsigned long long strtoull(const char*, char**, int) noexcept;
extern "C" int atoi(const char*) noexcept;
extern "C" long atol(const char*) noexcept;
extern "C" long long atoll(const char*) noexcept;
namespace std {using ::strtol,::strtoul,::strtoll,::strtoull,::atoi,::atol,::atoll;}
#include "native_allocation_api.hpp"
extern "C" void* calloc(__SIZE_TYPE__, __SIZE_TYPE__) noexcept;
extern "C" void* aligned_alloc(__SIZE_TYPE__, __SIZE_TYPE__) noexcept;
extern "C" void* realloc(void*, __SIZE_TYPE__) noexcept;
namespace std {using ::calloc,::aligned_alloc,::realloc;}
#if defined(__linux__) && defined(__x86_64__)
// Explicit writable NUL-terminated caller template ending in six X.
// Actual exclusive directory creation; returned pointer is that template.
// Failure preserves the original template and creates no usable directory.
extern "C" char* mkdtemp(char*) noexcept;
#endif
