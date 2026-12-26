// SPDX-License-Identifier: Apache-2.0
#ifndef CXC_MINIMAL_STRING_H
#define CXC_MINIMAL_STRING_H
#include <stddef.h>
/* Current SDK runtime archive's actual implemented subset. These
 * declarations do not on their own make an arbitrary pointer call safe. */
#ifdef __cplusplus
extern "C" {
#define CXC_MINIMAL_NOTHROW noexcept
#else
#define CXC_MINIMAL_NOTHROW
#endif
void* memcpy(void*, const void*, size_t) CXC_MINIMAL_NOTHROW;
void* memmove(void*, const void*, size_t) CXC_MINIMAL_NOTHROW;
void* memset(void*, int, size_t) CXC_MINIMAL_NOTHROW;
int memcmp(const void*, const void*, size_t) CXC_MINIMAL_NOTHROW;
size_t strlen(const char*) CXC_MINIMAL_NOTHROW;
int strcmp(const char*, const char*) CXC_MINIMAL_NOTHROW;
int strncmp(const char*, const char*, size_t) CXC_MINIMAL_NOTHROW;
#ifdef __cplusplus
}
#endif
#undef CXC_MINIMAL_NOTHROW
#endif
