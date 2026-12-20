// SPDX-License-Identifier: Apache-2.0
// OS services for standalone x86-64 applications. The allocator is designed
// for correctness and a small bootstrap footprint, not high allocation rates.
using usize = __SIZE_TYPE__;
using uptr = __UINTPTR_TYPE__;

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
namespace
{
long kernel(long nr, long a, long b = 0, long c = 0, long d = 0, long e = 0, long f = 0)
{
	register long r10 asm("r10") = d;
	register long r8 asm("r8") = e;
	register long r9 asm("r9") = f;
	long value;
	asm volatile("syscall" : "=a"(value) : "a"(nr), "D"(a), "S"(b), "d"(c),
	             "r"(r10), "r"(r8), "r"(r9) : "rcx", "r11", "cc", "memory");
	return value;
}
}
#else
#error No cxrt service implementation for this architecture
#endif

namespace
{
struct Block
{
	void* base;
	usize extent;
};
}

extern "C" void* cxrt_allocate(usize size, usize alignment) noexcept
{
	if (!alignment || (alignment & (alignment - 1)))
		return nullptr;
	if (alignment < alignof(Block))
		alignment = alignof(Block);
	if (!size)
		size = 1;
	usize overhead = alignment - 1 + sizeof(Block);
	if (size > __PTRDIFF_MAX__ || overhead > __PTRDIFF_MAX__ - size)
		return nullptr;
	const usize extent = size + overhead;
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
	const Block block{base, extent};
	__builtin_memcpy(reinterpret_cast<void*>(start - sizeof(block)), &block, sizeof(block));
	return reinterpret_cast<void*>(start);
}

extern "C" void cxrt_deallocate(void* ptr) noexcept
{
	if (!ptr)
		return;
	Block block;
	__builtin_memcpy(&block, static_cast<unsigned char*>(ptr) - sizeof(block), sizeof(block));
#ifdef _WIN64
	HeapFree(GetProcessHeap(), 0, block.base);
#else
	kernel(11, reinterpret_cast<long>(block.base), long(block.extent)); // munmap
#endif
}

extern "C" bool cxrt_write(int fd, const char* bytes, usize n) noexcept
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

extern "C" [[noreturn]] void cxrt_exit(int status) noexcept
{
#ifdef _WIN64
	ExitProcess(static_cast<unsigned>(status));
#else
	kernel(231, status); // exit_group
	__builtin_trap();
#endif
}
