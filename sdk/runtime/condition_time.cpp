// SPDX-License-Identifier: Apache-2.0
// Kept in its own archive member so ordinary waits do not import a clock.
#include "include/cx/condition_state.hpp"

#if defined(_WIN64)
extern "C"
{
__declspec(dllimport) int __stdcall QueryPerformanceCounter(long long*);
__declspec(dllimport) int __stdcall QueryPerformanceFrequency(long long*);
__declspec(dllimport) unsigned long __stdcall GetLastError();
__declspec(dllimport) int __stdcall WaitOnAddress(volatile void*, void*, __SIZE_TYPE__, unsigned long);
}
#elif defined(__linux__) && defined(__x86_64__)
#include "kernel.hpp"
#else
#error No standalone condition timer for this architecture
#endif

namespace cx::detail
{
namespace
{
constexpr ticks billion = 1000000000;
#if !defined(_WIN64)
struct timestamp { long seconds, nanos; };
#endif
}

ticks monotonic_ns() noexcept
{
#if defined(_WIN64)
	long long count, frequency;
	if (!QueryPerformanceFrequency(&frequency) || frequency <= 0 ||
	    !QueryPerformanceCounter(&count) || count < 0)
		__builtin_trap();
	const auto ns = __uint128_t(count) * billion / __uint128_t(frequency);
#else
	timestamp t{};
	if (kernel(228, 1, reinterpret_cast<long>(&t)) || t.seconds < 0) // CLOCK_MONOTONIC
		__builtin_trap();
	const auto ns = __uint128_t(t.seconds) * billion + ticks(t.nanos);
#endif
	return ns > max_time ? max_time : ticks(ns);
}

bool timed_wait32(const unsigned* word, unsigned expected, ticks end) noexcept
{
	const auto now = monotonic_ns();
	if (now >= end)
		return false;
#if defined(_WIN64)
	// Round up, reserve INFINITE for untimed waits and retry long waits.
	const ticks ms = 1 + (end - now - 1) / 1000000;
	const auto slice = static_cast<unsigned long>(ms < 0xffffffffULL ? ms : 0xfffffffeULL);
	if (!WaitOnAddress(const_cast<unsigned*>(word), &expected, sizeof(expected), slice) &&
	    GetLastError() != 1460) // ERROR_TIMEOUT
		__builtin_trap();
#else
	// FUTEX_WAIT_BITSET_PRIVATE uses an absolute monotonic deadline.
	timestamp time{long(end / billion), long(end % billion)};
	const long rc = kernel(202, reinterpret_cast<long>(word), 137, expected,
	                       reinterpret_cast<long>(&time), 0, -1);
	if (rc && rc != -4 && rc != -11 && rc != -110) // EINTR, EAGAIN, ETIMEDOUT
		__builtin_trap();
#endif
	// Retry early OS returns. The caller rechecks the phase as well.
	return monotonic_ns() < end;
}
}
