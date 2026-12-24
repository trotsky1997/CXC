// SPDX-License-Identifier: Apache-2.0
#pragma once

namespace cxcrt
{
int* errno_location() noexcept;
}
extern "C" int* cxcrt_errno_location() noexcept;
extern "C" int* cx_errno_location() noexcept;
extern "C" long strtol(const char*, char**, int) noexcept;
extern "C" unsigned long strtoul(const char*, char**, int) noexcept;
extern "C" long long strtoll(const char*, char**, int) noexcept;
extern "C" unsigned long long strtoull(const char*, char**, int) noexcept;
extern "C" int atoi(const char*) noexcept;
extern "C" long atol(const char*) noexcept;
extern "C" long long atoll(const char*) noexcept;
namespace std
{
using ::strtol;
using ::strtoul;
using ::strtoll;
using ::strtoull;
using ::atoi;
using ::atol;
using ::atoll;
}
