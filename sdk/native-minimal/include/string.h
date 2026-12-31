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
#ifndef __cplusplus
void* memchr(const void*, int, size_t) CXC_MINIMAL_NOTHROW;
#endif
#ifdef __cplusplus
}

// The installed string provider owns the single unmangled C symbol.
// C++ exposes its const-correct overloads without declaring a second
// provider or casting away const at either call site.
// Some C declaration headers include this file inside extern "C".
extern "C++" {
namespace cxc_minimal_string_detail {
extern "C" void* memchr(const void*, int, size_t) noexcept;
}
inline void* memchr(void* data, int value, size_t count) noexcept {
    return cxc_minimal_string_detail::memchr(data, value, count);
}
inline const void* memchr(const void* data, int value, size_t count) noexcept {
    return cxc_minimal_string_detail::memchr(data, value, count);
}
}
#endif
#undef CXC_MINIMAL_NOTHROW
#endif
