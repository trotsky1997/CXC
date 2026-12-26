// SPDX-License-Identifier: Apache-2.0
#include "include/cx/clocks.hpp"
#include "clock_nanoseconds.hpp"
#if defined(__linux__) && defined(__x86_64__)
#include "native_clock_linux.hpp"
#elif defined(_WIN64)
struct CxFileTime { unsigned long low, high; };
struct CxCounter { long long value; };
extern "C" {
__declspec(dllimport) void __stdcall GetSystemTimePreciseAsFileTime(CxFileTime*);
__declspec(dllimport) int __stdcall QueryPerformanceCounter(CxCounter*);
__declspec(dllimport) int __stdcall QueryPerformanceFrequency(CxCounter*);
}
#else
#error No cx runtime clock implementation for this target
#endif
namespace {
using u64 = unsigned long long;
}
extern "C" bool cxcrt_realtime_ns(u64* out) noexcept {
#ifdef __linux__
    return out&&cxc_native_clock::read_linux_clock(0,*out);
#else
    if (!out) return false;
    CxFileTime value{};
    GetSystemTimePreciseAsFileTime(&value);
    const u64 ticks = (static_cast<u64>(value.high) << 32) | value.low;
    constexpr u64 unix_epoch = 116444736000000000ULL;
    if (ticks < unix_epoch) return false;
    u64 result;
    if (__builtin_mul_overflow(ticks - unix_epoch, 100ULL, &result)) return false;
    *out = result;
    return true;
#endif
}
extern "C" bool cxcrt_monotonic_ns(u64* out) noexcept {
#ifdef __linux__
    return out&&cxc_native_clock::read_linux_clock(1,*out);
#else
    if (!out) return false;
    CxCounter count{}, rate{};
    if (!QueryPerformanceCounter(&count) || !QueryPerformanceFrequency(&rate) ||
        count.value < 0 || rate.value <= 0) return false;
    const u64 ticks = static_cast<u64>(count.value), frequency = static_cast<u64>(rate.value);
    u64 scaled, result;
    if (__builtin_mul_overflow(ticks % frequency, 1000000000ULL, &scaled) ||
        !cxc_native_clock::checked_nanoseconds(ticks / frequency, scaled / frequency, result)) return false;
    *out = result;
    return true;
#endif
}
