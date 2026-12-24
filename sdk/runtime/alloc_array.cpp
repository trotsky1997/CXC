// SPDX-License-Identifier: Apache-2.0
#include <cx/alloc_array.hpp>
#include <cx/errno.hpp>

using usize = __SIZE_TYPE__;

extern "C" void* realloc(void*, usize) noexcept;

extern "C" void* reallocarray(void* ptr, usize count, usize size) noexcept
{
	usize total = 0;
	if (__builtin_mul_overflow(count, size, &total))
	{
		if (int* err = cx_errno_location())
			*err = CX_ENOMEM;
		return nullptr;
	}

	void* next = realloc(ptr, total);
	if (!next && total != 0)
	{
		if (int* err = cx_errno_location())
			*err = CX_ENOMEM;
	}
	return next;
}
