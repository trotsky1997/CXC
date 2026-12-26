// SPDX-License-Identifier: Apache-2.0
// OS services for standalone x86-64 applications. The allocator is designed
// for correctness and a small bootstrap footprint, not high allocation rates.
using usize = __SIZE_TYPE__;
using uptr = __UINTPTR_TYPE__;
#include "include/cx/checked_allocation_extent.hpp"

#if defined(_WIN64)
extern "C"
{
__declspec(dllimport) void* __stdcall GetProcessHeap();
__declspec(dllimport) void* __stdcall HeapAlloc(void*, unsigned long, usize);
__declspec(dllimport) int __stdcall HeapFree(void*, unsigned long, void*);
__declspec(dllimport) void* __stdcall GetStdHandle(unsigned long);
__declspec(dllimport) int __stdcall WriteFile(void*, const void*, unsigned long, unsigned long*, void*);
[[noreturn]] __declspec(dllimport) void __stdcall ExitProcess(unsigned int);
}
#elif defined(__x86_64__) && defined(__linux__)
#include "kernel.hpp"
#else
#error No cxcrt service implementation for this architecture
#endif

namespace
{
struct Block
{
	void* base;
	usize extent, requested;
};
}

extern "C" void* cxcrt_allocate(usize size, usize alignment) noexcept
{
	if (!alignment || (alignment & (alignment - 1)))
		return nullptr;
	if (alignment < alignof(Block))
		alignment = alignof(Block);
	if (!size)
		size = 1;
	usize overhead = alignment - 1 + sizeof(Block);
	const usize extent = cx::rt::checked_allocation_extent(size, overhead);
	if (!extent)
		return nullptr;
#ifdef _WIN64
	void* base = HeapAlloc(GetProcessHeap(), 0, extent);
	if (!base)
		return nullptr;
#else
	// mmap(NULL, extent, PROT_READ|PROT_WRITE, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0)
	long p = kernel(9, 0, long(extent), 3, 0x22, -1);
	if (p < 0)
		return nullptr;
	void* base = reinterpret_cast<void*>(p);
#endif
	uptr start = (reinterpret_cast<uptr>(base) + overhead) & ~(uptr(alignment) - 1);
	const Block block{base, extent, size};
	__builtin_memcpy(reinterpret_cast<void*>(start - sizeof(block)), &block, sizeof(block));
	return reinterpret_cast<void*>(start);
}

namespace
{
Block allocation(const void* ptr) noexcept
{
	Block block;
	__builtin_memcpy(&block, static_cast<const unsigned char*>(ptr) - sizeof(block), sizeof(block));
	return block;
}
}

extern "C" usize cxcrt_allocation_size(const void* ptr) noexcept
{
	return ptr ? allocation(ptr).requested : 0;
}

extern "C" void cxcrt_deallocate(void* ptr) noexcept
{
	if (!ptr)
		return;
	const Block block = allocation(ptr);
#ifdef _WIN64
	HeapFree(GetProcessHeap(), 0, block.base);
#else
	kernel(11, reinterpret_cast<long>(block.base), long(block.extent)); // munmap
#endif
}

extern "C" bool cxcrt_write(int fd, const char* bytes, usize n) noexcept
{
	if ((fd != 1 && fd != 2) || (!bytes && n))
		return false;
#ifdef _WIN64
	void* handle = GetStdHandle(fd == 1 ? -11UL : -12UL);
#endif
	while (n)
	{
		usize chunk = n > 0x100000 ? 0x100000 : n;
#ifdef _WIN64
		unsigned long count = 0;
		if (!WriteFile(handle, bytes, static_cast<unsigned long>(chunk), &count, nullptr) || !count)
			return false;
#else
		long count = kernel(1, fd, reinterpret_cast<long>(bytes), long(chunk));
		if (count == -4) // EINTR
			continue;
		if (count <= 0)
			return false;
#endif
		bytes += count;
		n -= count;
	}
	return true;
}

extern "C" [[noreturn]] void cxcrt_exit(int status) noexcept
{
#ifdef _WIN64
	ExitProcess(static_cast<unsigned>(status));
#else
	kernel(231, status); // exit_group
	__builtin_trap();
#endif
}
