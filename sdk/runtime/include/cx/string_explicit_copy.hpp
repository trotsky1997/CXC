// SPDX-License-Identifier: Apache-2.0
#pragma once

// Freestanding byte operations. The caller supplies valid ranges; memccpy
// requires non-overlapping source/destination, as the ordinary C API does.
#ifdef __cplusplus
extern "C" {
#define CX_EXPLICIT_COPY_NOEXCEPT noexcept
#else
#define CX_EXPLICIT_COPY_NOEXCEPT
#endif
void* memccpy(void* destination, const void* source, int c, __SIZE_TYPE__ count) CX_EXPLICIT_COPY_NOEXCEPT;
void* memset_explicit(void* destination, int c, __SIZE_TYPE__ count) CX_EXPLICIT_COPY_NOEXCEPT;
#ifdef __cplusplus
}
namespace std { using ::memccpy, ::memset_explicit; }
#endif
#undef CX_EXPLICIT_COPY_NOEXCEPT
