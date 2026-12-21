// SPDX-License-Identifier: Apache-2.0
// Private, naturally aligned 32-bit waits. A caller must recheck its own
// predicate after return. This object is linked only if a wait or wake is used.
static_assert(sizeof(unsigned) == 4);
#if defined(_WIN64)
extern "C" {
__declspec(dllimport) int __stdcall WaitOnAddress(volatile void*, void*, __SIZE_TYPE__, unsigned long);
__declspec(dllimport) void __stdcall WakeByAddressAll(void*);
__declspec(dllimport) void __stdcall WakeByAddressSingle(void*);
}
#elif defined(__linux__) && defined(__x86_64__)
namespace {
long futex(const unsigned* address, long op, unsigned value) noexcept
{
	register long timeout asm("r10") = 0;
	long result;
	asm volatile("syscall"
				 : "=a"(result)
				 : "a"(202L), "D"(address), "S"(op), "d"(long(value)), "r"(timeout)
				 : "rcx", "r11", "cc", "memory");
	return result;
}
}
#else
#error No cxrt wait implementation for this architecture
#endif

extern "C" void cxrt_wait32(const unsigned* address, unsigned expected) noexcept
{
#if defined(_WIN64)
	if (!WaitOnAddress(const_cast<unsigned*>(address), &expected, sizeof(expected), 0xffffffffUL))
		__builtin_trap();
#else
	const long result = futex(address, 128, expected); // FUTEX_WAIT_PRIVATE
	if (result < 0 && result != -4 && result != -11)
		__builtin_trap(); // EINTR, EAGAIN
#endif
}

extern "C" void cxrt_wake32(const unsigned* address, bool all) noexcept
{
#if defined(_WIN64)
	if (all)
		WakeByAddressAll(const_cast<unsigned*>(address));
	else
		WakeByAddressSingle(const_cast<unsigned*>(address));
#else
	if (futex(address, 129, all ? __INT_MAX__ : 1) < 0)
		__builtin_trap(); // FUTEX_WAKE_PRIVATE
#endif
}
