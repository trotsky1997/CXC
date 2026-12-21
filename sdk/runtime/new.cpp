// SPDX-License-Identifier: Apache-2.0
using usize = __SIZE_TYPE__;
namespace std {
enum class align_val_t : usize;
struct nothrow_t
{
	explicit nothrow_t() = default;
};
extern const nothrow_t nothrow{};

using new_handler = void (*)();
static new_handler on_failure;

new_handler get_new_handler() noexcept
{
	return __atomic_load_n(&on_failure, __ATOMIC_ACQUIRE);
}

new_handler set_new_handler(new_handler action) noexcept
{
	return __atomic_exchange_n(&on_failure, action, __ATOMIC_ACQ_REL);
}
}

extern "C" void* cxcrt_allocate(usize, usize) noexcept;
extern "C" void cxcrt_deallocate(void*) noexcept;

namespace {
constexpr usize default_alignment = __STDCPP_DEFAULT_NEW_ALIGNMENT__;
void* allocate(usize n, usize alignment) noexcept
{
	for (;;)
	{
		if (void* value = cxcrt_allocate(n, alignment))
			return value;
		auto handler = std::get_new_handler();
		if (!handler)
			return nullptr;
		handler();
	}
}

void* required(usize n, usize alignment)
{
	if (void* value = allocate(n, alignment))
		return value;
	// This profile deliberately has no exception unwinder.
	__builtin_trap();
}
}

void* operator new(usize n)
{
	return required(n, default_alignment);
}
void* operator new[](usize n)
{
	return required(n, default_alignment);
}
void* operator new(usize n, std::align_val_t a)
{
	return required(n, usize(a));
}
void* operator new[](usize n, std::align_val_t a)
{
	return required(n, usize(a));
}
void* operator new(usize n, const std::nothrow_t&) noexcept
{
	return allocate(n, default_alignment);
}
void* operator new[](usize n, const std::nothrow_t&) noexcept
{
	return allocate(n, default_alignment);
}
void* operator new(usize n, std::align_val_t a, const std::nothrow_t&) noexcept
{
	return allocate(n, usize(a));
}
void* operator new[](usize n, std::align_val_t a, const std::nothrow_t&) noexcept
{
	return allocate(n, usize(a));
}

void operator delete(void* p) noexcept
{
	cxcrt_deallocate(p);
}
void operator delete[](void* p) noexcept
{
	cxcrt_deallocate(p);
}
void operator delete(void* p, usize) noexcept
{
	cxcrt_deallocate(p);
}
void operator delete[](void* p, usize) noexcept
{
	cxcrt_deallocate(p);
}
void operator delete(void* p, std::align_val_t) noexcept
{
	cxcrt_deallocate(p);
}
void operator delete[](void* p, std::align_val_t) noexcept
{
	cxcrt_deallocate(p);
}
void operator delete(void* p, usize, std::align_val_t) noexcept
{
	cxcrt_deallocate(p);
}
void operator delete[](void* p, usize, std::align_val_t) noexcept
{
	cxcrt_deallocate(p);
}
void operator delete(void* p, const std::nothrow_t&) noexcept
{
	cxcrt_deallocate(p);
}
void operator delete[](void* p, const std::nothrow_t&) noexcept
{
	cxcrt_deallocate(p);
}
void operator delete(void* p, std::align_val_t, const std::nothrow_t&) noexcept
{
	cxcrt_deallocate(p);
}
void operator delete[](void* p, std::align_val_t, const std::nothrow_t&) noexcept
{
	cxcrt_deallocate(p);
}
