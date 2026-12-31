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
using uptr = __UINTPTR_TYPE__;
#include "include/cx/native_thread_control_abi.hpp"
#include "include/cx/native_placement_new.hpp"
extern "C" void* cxcrt_allocate(usize,usize) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;

// The actual Native linker owns the one TLS template and initial block.
// The absolute alignment symbol is an address value, never dereferenced.
extern "C" {
extern unsigned char __cppgm_tls_template_start[];
extern unsigned char __cppgm_tls_template_end[];
extern unsigned char __cppgm_tls_block_start[];
extern unsigned char __cppgm_tls_thread_pointer[];
extern unsigned char __cppgm_tls_template_alignment[];
}
namespace {
using cx::native::thread_abi::Control;
constexpr usize max_static_tls=16UL<<20;
}

// Exact same Variant-II distance/alignment as the target's generated
// initial TCB. Worker teardown consumes its owned heap block only after
// child-clear-tid has signaled real native completion.
extern "C" void* cxcrt_make_tls() noexcept {
    const uptr first=reinterpret_cast<uptr>(__cppgm_tls_template_start);
    const uptr end=reinterpret_cast<uptr>(__cppgm_tls_template_end);
    const uptr initial=reinterpret_cast<uptr>(__cppgm_tls_block_start);
    const uptr tp=reinterpret_cast<uptr>(__cppgm_tls_thread_pointer);
    const usize alignment=reinterpret_cast<uptr>(__cppgm_tls_template_alignment);
    if(alignment<alignof(Control) || alignment>max_static_tls ||
       (alignment&(alignment-1)) || end<first || tp<initial)
        return nullptr;
    const usize image_bytes=end-first;
    const usize distance=tp-initial;
    if(!distance || distance>max_static_tls || image_bytes>distance ||
       (distance&(alignment-1)) || (initial&(alignment-1)) ||
       distance>__PTRDIFF_MAX__-sizeof(Control))
        return nullptr;
    auto* base=static_cast<unsigned char*>(cxcrt_allocate(distance+sizeof(Control),alignment));
    if(!base)return nullptr;
    __builtin_memset(base,0,distance);
    if(image_bytes)__builtin_memcpy(base,__cppgm_tls_template_start,image_bytes);
    auto* address=reinterpret_cast<Control*>(base+distance);
    return ::new(static_cast<void*>(address)) Control{address,base,0,0};
}

extern "C" void cxcrt_free_tls(void* pointer) noexcept {
    if(!pointer)return;
    auto* control=static_cast<Control*>(pointer);
    if(control->self!=control || !control->storage)__builtin_trap();
    void* storage=control->storage;
    control->~Control();
    cxcrt_deallocate(storage);
}

extern "C" void cxcrt_stack_bounds(void* pointer,usize low,usize high) noexcept {
    auto* control=static_cast<Control*>(pointer);
    if(!control || control->self!=control || low>=high)__builtin_trap();
    control->floor=low;
    control->ceiling=high;
}

#else
#error No executable TLS layout for this platform
#endif
