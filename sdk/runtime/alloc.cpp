// SPDX-License-Identifier: Apache-2.0
// Standalone C allocation. Each block records its requested size separately
// from any alignment padding and OS bookkeeping.
using usize = __SIZE_TYPE__;
extern "C" void* cxcrt_allocate(usize, usize) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;
extern "C" usize cxcrt_allocation_size(const void*) noexcept;
extern "C" void* memcpy(void*,const void*,usize) noexcept;
extern "C" void* memset(void*,int,usize) noexcept;

extern "C" void* malloc(usize size) noexcept
{
	return cxcrt_allocate(size, __BIGGEST_ALIGNMENT__);
}

extern "C" void* aligned_alloc(usize alignment, usize size) noexcept
{
	if (!alignment || (alignment & (alignment - 1)) || size % alignment)
		return nullptr;
	return cxcrt_allocate(size, alignment);
}

extern "C" void free(void* ptr) noexcept
{
	cxcrt_deallocate(ptr);
}

extern "C" void* calloc(usize n, usize element) noexcept
{
	usize size;
	if (__builtin_mul_overflow(n, element, &size))
		return nullptr;
	void* p = malloc(size);
	if (p && size)
		memset(p, 0, size);
	return p;
}

extern "C" void* realloc(void* ptr, usize size) noexcept
{
	if (!ptr)
		return malloc(size);
	if (!size)
	{
		free(ptr);
		return nullptr;
	}
	const usize old = cxcrt_allocation_size(ptr);
	if (size == old)
		return ptr;
	void* next = malloc(size);
	if (!next)
		return nullptr;
	memcpy(next, ptr, old < size ? old : size);
	free(ptr);
	return next;
}
