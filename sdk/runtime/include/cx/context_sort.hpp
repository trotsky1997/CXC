// SPDX-License-Identifier: Apache-2.0
#pragma once

#ifdef __SIZE_TYPE__
typedef __SIZE_TYPE__ cx_size_t;
#elif defined(__cplusplus)
typedef decltype(sizeof(0)) cx_size_t;
#else
typedef unsigned long cx_size_t;
#endif

#ifdef __cplusplus
extern "C" {
#define CX_CONTEXT_SORT_NOEXCEPT noexcept
#else
#define CX_CONTEXT_SORT_NOEXCEPT
#endif

// Comparator receiving left element, right element, and caller-supplied context.
typedef int (*cx_compare_context_fn)(const void* left, const void* right, void* context);

// Sorts `count` elements of `width` bytes in `array` using `compare` and `context`.
// Returns 0 on success, or -1 on invalid arguments or size overflow (setting *cx_errno_location()).
int cx_qsort_context(void* array, cx_size_t count, cx_size_t width,
                     cx_compare_context_fn compare, void* context) CX_CONTEXT_SORT_NOEXCEPT;

// Binary-searches sorted `array` of `count` elements of `width` bytes for `key`.
// Returns a matching element pointer, or null if not found or on error (setting *cx_errno_location()).
void* cx_bsearch_context(const void* key, const void* array, cx_size_t count, cx_size_t width,
                         cx_compare_context_fn compare, void* context) CX_CONTEXT_SORT_NOEXCEPT;

#ifdef __cplusplus
}
#endif

#undef CX_CONTEXT_SORT_NOEXCEPT
