// SPDX-License-Identifier: Apache-2.0
#pragma once

typedef __SIZE_TYPE__ size_t;

#ifdef __cplusplus
extern "C" {
#define CX_STRINGS_NOEXCEPT noexcept
#else
#define CX_STRINGS_NOEXCEPT
#endif

int ffs(int value) CX_STRINGS_NOEXCEPT;
int ffsl(long value) CX_STRINGS_NOEXCEPT;
int ffsll(long long value) CX_STRINGS_NOEXCEPT;

int strcasecmp(const char* lhs, const char* rhs) CX_STRINGS_NOEXCEPT;
int strncasecmp(const char* lhs, const char* rhs, size_t n) CX_STRINGS_NOEXCEPT;

int bcmp(const void* lhs, const void* rhs, size_t n) CX_STRINGS_NOEXCEPT;
void bcopy(const void* src, void* dst, size_t n) CX_STRINGS_NOEXCEPT;
void bzero(void* dst, size_t n) CX_STRINGS_NOEXCEPT;

#undef CX_STRINGS_NOEXCEPT
#ifdef __cplusplus
}
#endif
