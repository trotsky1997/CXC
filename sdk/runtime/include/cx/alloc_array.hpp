// SPDX-License-Identifier: Apache-2.0
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// Reallocate an array of count elements of size bytes each with checked multiplication.
// On multiplication overflow or allocation failure, sets cx_errno_location() to CX_ENOMEM,
// preserves ptr unmodified, and returns nullptr. When total size is zero, follows realloc semantics.
#ifdef __cplusplus
void* reallocarray(void* ptr, __SIZE_TYPE__ count, __SIZE_TYPE__ size) noexcept;
#else
void* reallocarray(void* ptr, __SIZE_TYPE__ count, __SIZE_TYPE__ size);
#endif

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
namespace cx
{

// Computes count * element_size without overflow; returns false on overflow.
inline constexpr bool checked_array_bytes(__SIZE_TYPE__ count,
                                          __SIZE_TYPE__ element_size,
                                          __SIZE_TYPE__& total_bytes) noexcept
{
	return !__builtin_mul_overflow(count, element_size, &total_bytes);
}

// Allocates uninitialized storage for count elements of T with overflow checking.
template <typename T>
inline T* alloc_array(__SIZE_TYPE__ count) noexcept
{
	static_assert(alignof(T) <= __BIGGEST_ALIGNMENT__,
	              "cx::alloc_array requires alignment <= __BIGGEST_ALIGNMENT__");
	return static_cast<T*>(::reallocarray(nullptr, count, sizeof(T)));
}

// Allocates zero-initialized storage for count elements of T with overflow checking.
template <typename T>
inline T* calloc_array(__SIZE_TYPE__ count) noexcept
{
	static_assert(alignof(T) <= __BIGGEST_ALIGNMENT__,
	              "cx::calloc_array requires alignment <= __BIGGEST_ALIGNMENT__");
	void* ptr = ::reallocarray(nullptr, count, sizeof(T));
	if (ptr && count)
		__builtin_memset(ptr, 0, count * sizeof(T));
	return static_cast<T*>(ptr);
}

// Reallocates an array of count elements of T, preserving ptr on overflow or failure.
template <typename T>
inline T* realloc_array(T* ptr, __SIZE_TYPE__ count) noexcept
{
	static_assert(alignof(T) <= __BIGGEST_ALIGNMENT__,
	              "cx::realloc_array requires alignment <= __BIGGEST_ALIGNMENT__");
	return static_cast<T*>(::reallocarray(ptr, count, sizeof(T)));
}

// Frees an array previously allocated with alloc_array, calloc_array, realloc_array, or reallocarray.
template <typename T>
inline void free_array(T* ptr) noexcept
{
	if (ptr)
		(void)::reallocarray(ptr, 0, 1);
}

} // namespace cx
#endif
