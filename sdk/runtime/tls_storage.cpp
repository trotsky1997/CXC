// SPDX-License-Identifier: Apache-2.0
// Initial executable TLS. The freestanding driver links one static image
// and never loads shared objects into its private C++ runtime.
using usize = __SIZE_TYPE__;
extern "C" void cxcabi_finish_tls() noexcept;

#ifdef _WIN64
namespace
{
using Callback = void (__stdcall*)(void*, unsigned long, void*);
struct TlsDirectory
{
	const void* first;
	const void* limit;
	unsigned long* index;
	Callback const* callbacks;
	unsigned long zero;
	unsigned long flags;
};
static_assert(sizeof(TlsDirectory) == 40);

void __stdcall detach(void*, unsigned long reason, void*)
{
	if (reason == 3) // DLL_THREAD_DETACH
		cxcabi_finish_tls();
}
constexpr Callback callbacks[] = {detach, nullptr};
}

// MinGW ld's .tls boundaries include all contributions, including the
// section-relative offsets and padding emitted for over-aligned objects.
extern "C"
{
extern unsigned char ___tls_start__[], ___tls_end__[];
// The driver binds the PE names only at a freestanding link. A hosted
// executable may also use allocation and synchronization from libcxcrt.
unsigned long cxcrt_tls_index;
extern const TlsDirectory cxcrt_tls_directory __attribute__((used)) =
	{___tls_start__, ___tls_end__, &cxcrt_tls_index, callbacks, 0, 0};
}

#elif defined(__linux__) && defined(__x86_64__)
#include "kernel.hpp"
extern "C" void* cxcrt_allocate(usize, usize) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;
extern "C" [[noreturn]] void cxcrt_exit(int) noexcept;

namespace
{
struct Segment
{
	unsigned type, flags;
	usize offset, vaddr, paddr, file_size, size, alignment;
};
static_assert(sizeof(Segment) == 56);

struct Layout
{
	const void* image;
	usize bytes, distance, alignment;
};
Layout layout;
usize header, header_bytes, frame_base, frame_limit;

struct Control
{
	Control* self; // SysV x86-64 loads the thread pointer from %fs:0.
	void* storage;
	usize floor, ceiling;
};
}

// Variant II. The TLS block starts below the aligned thread pointer.
// Preserve the first byte's congruence, including a skewed PT_TLS image.
extern "C" void* cxcrt_make_tls() noexcept
{
	const auto& l = layout;
	if (!l.alignment || l.distance > __PTRDIFF_MAX__ - sizeof(Control))
		return nullptr;
	auto* base = static_cast<unsigned char*>(cxcrt_allocate(l.distance + sizeof(Control), l.alignment));
	if (!base)
		return nullptr;
	__builtin_memset(base, 0, l.distance);
	const usize offset = reinterpret_cast<usize>(l.image) & (l.alignment - 1);
	if (l.bytes)
		__builtin_memcpy(base + offset, l.image, l.bytes);
	auto* tp = reinterpret_cast<Control*>(base + l.distance);
	const Control control{tp, base, 0, 0};
	__builtin_memcpy(tp, &control, sizeof(control));
	return tp;
}

extern "C" void cxcrt_free_tls(void* tp) noexcept
{
	if (tp)
		cxcrt_deallocate(static_cast<Control*>(tp)->storage);
}

extern "C" void cxcrt_stack_bounds(void* pointer, usize low, usize high) noexcept
{
	auto* self = static_cast<Control*>(pointer);
	self->floor = low;
	self->ceiling = high;
}

// All addresses refer to the one executable image. Unwind access is limited
// to a readable PT_LOAD segment and the caller's own live stack.
extern "C" bool cxcrt_frame_bounds(usize* table, usize* length, usize* low, usize* high,
                                  usize cursor, usize* top) noexcept
{
	Control* self;
	asm("mov %%fs:0,%0" : "=r"(self));
	if (!header || cursor < self->floor || cursor >= self->ceiling)
		return false;
	*table = header;
	*length = header_bytes;
	*low = frame_base;
	*high = frame_limit;
	*top = self->ceiling;
	return true;
}

extern "C" void cxcrt_init_tls(usize* stack) noexcept
{
	auto aux = stack + stack[0] + 2;
	while (*aux)
		++aux;
	const Segment* headers = nullptr;
	usize count = 0, stride = 0;
	for (++aux; aux[0]; aux += 2)
	{
		switch (aux[0])
		{
		case 3: headers = reinterpret_cast<const Segment*>(aux[1]); break; // AT_PHDR
		case 4: stride = aux[1]; break;
		case 5: count = aux[1]; break;
		}
	}
	if (!headers || !count || stride != sizeof(Segment))
		cxcrt_exit(127);
	usize bias = 0;
	const Segment* tls = nullptr;
	const Segment* frames = nullptr;
	for (usize i = 0; i < count; ++i)
	{
		if (headers[i].type == 6) // PT_PHDR
			bias = reinterpret_cast<usize>(headers) - headers[i].vaddr;
		if (headers[i].type == 7) // PT_TLS
			tls = headers + i;
		if (headers[i].type == 0x6474e550) // PT_GNU_EH_FRAME
			frames = headers + i;
	}
	if (frames && frames->file_size >= 12)
	{
		for (usize i = 0; i < count; ++i)
		{
			const auto& p = headers[i];
			if (p.type != 1 || !(p.flags & 4) || p.vaddr > frames->vaddr ||
			    p.file_size < frames->file_size || frames->vaddr - p.vaddr > p.file_size - frames->file_size)
				continue;
			frame_base = bias + p.vaddr;
			frame_limit = frame_base + p.file_size;
			header = bias + frames->vaddr;
			header_bytes = frames->file_size;
			break;
		}
	}
	// Retain a thread control record even for binaries without .tdata or .tbss.
	const Segment empty{0, 0, 0, 0, 0, 0, 0, alignof(Control)};
	if (!tls || !tls->size)
		tls = &empty;
	const usize a = tls->alignment ? tls->alignment : 1;
	if ((a & (a - 1)) || tls->file_size > tls->size || a > __PTRDIFF_MAX__ / 2)
		cxcrt_exit(127);
	const usize skew = tls->vaddr & (a - 1);
	usize distance = 0;
	if (__builtin_add_overflow(tls->size, skew + a - 1, &distance))
		cxcrt_exit(127);
	distance &= ~(a - 1);
	layout = {reinterpret_cast<const void*>(bias + tls->vaddr), tls->file_size, distance, a};
	void* tp = cxcrt_make_tls();
	if (!tp)
		cxcrt_exit(127);
	cxcrt_stack_bounds(tp, 0, reinterpret_cast<usize>(stack));
	const long status = kernel(158, 0x1002, reinterpret_cast<long>(tp)); // ARCH_SET_FS
	if (status)
		cxcrt_exit(127);
}
#else
#error No executable TLS layout for this platform
#endif
