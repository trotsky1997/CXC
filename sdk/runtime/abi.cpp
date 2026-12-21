// SPDX-License-Identifier: Apache-2.0
// Minimal Itanium-style protected initialization and teardown, also used
// by the MinGW C++ frontend. No dependency on a host CRT or thread library.
using guard = unsigned long long;
using usize = __SIZE_TYPE__;
extern "C" void* cxrt_allocate(usize, usize) noexcept;
extern "C" void cxrt_deallocate(void*) noexcept;

extern "C" int __cxa_guard_acquire(guard* state)
{
	// Generated inline fast paths inspect the first byte. Keep it zero
	// until the protected object's initialization has completed.
	for (;;)
	{
		guard previous = 0;
		if (__atomic_compare_exchange_n(state, &previous, 256, false, __ATOMIC_ACQUIRE, __ATOMIC_ACQUIRE))
			return 1;
		if (previous & 1)
			return 0;
		__builtin_ia32_pause();
	}
}

extern "C" void __cxa_guard_release(guard* state)
{
	__atomic_store_n(state, guard(1), __ATOMIC_RELEASE);
}

extern "C" void __cxa_guard_abort(guard* state)
{
	__atomic_store_n(state, guard(0), __ATOMIC_RELEASE);
}

extern "C" {
void* __dso_handle = &__dso_handle;
}

namespace {
struct ExitAction
{
	void (*destroy)(void*);
	void (*plain)();
	void* object;
	void* dso;
	ExitAction* next;
};
ExitAction* actions;
unsigned char busy;

void lock()
{
	while (__atomic_test_and_set(&busy, __ATOMIC_ACQUIRE))
		__builtin_ia32_pause();
}

void unlock()
{
	__atomic_clear(&busy, __ATOMIC_RELEASE);
}

int append(ExitAction action)
{
	auto p = static_cast<ExitAction*>(cxrt_allocate(sizeof(ExitAction), alignof(ExitAction)));
	if (!p)
		return -1;
	lock();
	action.next = actions;
	__builtin_memcpy(p, &action, sizeof(action));
	actions = p;
	unlock();
	return 0;
}
}

extern "C" int __cxa_atexit(void (*fn)(void*), void* arg, void* dso)
{
	return append({ fn, nullptr, arg, dso, nullptr });
}

extern "C" int atexit(void (*fn)())
{
	return append({ nullptr, fn, nullptr, __dso_handle, nullptr });
}

extern "C" void __cxa_finalize(void* dso)
{
	for (;;)
	{
		lock();
		ExitAction** it = &actions;
		while (*it && dso && (*it)->dso != dso)
			it = &(*it)->next;
		auto action = *it;
		if (action)
			*it = action->next;
		unlock();
		if (!action)
			break;

		// User code may register additional destructors or finalize a DSO.
		// Detaching first ensures reentrant callbacks are invoked only once.
		auto copy = *action;
		cxrt_deallocate(action);
		if (copy.plain)
			copy.plain();
		else
			copy.destroy(copy.object);
	}
}

extern "C" [[noreturn]] void __cxa_pure_virtual()
{
	__builtin_trap();
}

extern "C" [[noreturn]] void __cxa_deleted_virtual()
{
	__builtin_trap();
}

extern "C" [[noreturn]] void abort()
{
	__builtin_trap();
}

// libstdc++ freestanding debug and hardened headers retain precondition
// checks at -O0 and with _GLIBCXX_ASSERTIONS. Never compile those checks out.
namespace std {
[[noreturn, gnu::cold]] void __glibcxx_assert_fail(const char*, int, const char*, const char*) noexcept
{
	__builtin_trap();
}
}

namespace std {
using terminate_handler = void (*)();

namespace {
[[noreturn]] void trap()
{
	__builtin_trap();
}
constinit terminate_handler terminate_action = trap;
}

terminate_handler set_terminate(terminate_handler action) noexcept
{
	return __atomic_exchange_n(&terminate_action, action ? action : trap, __ATOMIC_ACQ_REL);
}

terminate_handler get_terminate() noexcept
{
	return __atomic_load_n(&terminate_action, __ATOMIC_ACQUIRE);
}

[[noreturn, gnu::cold]] void terminate() noexcept
{
	get_terminate()();
	trap();
}

// This runtime is built without an exception unwinder.
int uncaught_exceptions() noexcept
{
	return 0;
}
}
