// SPDX-License-Identifier: Apache-2.0
#include <cx/time_resolution.hpp>

#if defined(__linux__) && defined(__x86_64__)
#include "kernel.hpp"
#elif defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace cx::calendar
{
namespace
{
#if defined(__linux__) && defined(__x86_64__)
// Linux x86-64 clock_getres ABI.
struct kernel_timespec
{
    long seconds;
    long nanoseconds;
};
static_assert(sizeof(long) == 8);
#endif

 time_status read_resolution(native_clock clock, std::timespec* out) noexcept
{
#if defined(__linux__) && defined(__x86_64__)
    constexpr long clock_getres_syscall = 229;
    const long clock_id = clock == native_clock::realtime ? 0 : 1;
    kernel_timespec result{};
    if (kernel(clock_getres_syscall, clock_id, reinterpret_cast<long>(&result)) < 0)
        return time_status::unavailable;
    if (result.seconds < 0 || result.nanoseconds < 0 || result.nanoseconds >= 1000000000L)
        return time_status::range;
    std::timespec converted{};
    converted.tv_sec = result.seconds;
    converted.tv_nsec = result.nanoseconds;
    *out = converted;
    return time_status::ok;
#elif defined(_WIN32)
    unsigned long long nanoseconds = 0;
    if (clock == native_clock::realtime)
    {
        // Windows reports the system timer increment in 100 ns units.
        // This is the system timer resolution, not a measurement of the
        // precision of individual precise wall-clock reads.
        DWORD adjustment = 0;
        DWORD increment = 0;
        BOOL disabled = FALSE;
        if (!GetSystemTimeAdjustment(&adjustment, &increment, &disabled) || increment == 0)
            return time_status::unavailable;
        nanoseconds = static_cast<unsigned long long>(increment) * 100ULL;
    }
    else
    {
        LARGE_INTEGER frequency{};
        if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0)
            return time_status::unavailable;
        const auto hz = static_cast<unsigned long long>(frequency.QuadPart);
        // Round up to whole nanoseconds when a counter tick is fractional.
        nanoseconds = 1000000000ULL / hz + (1000000000ULL % hz != 0);
    }
    std::timespec converted{};
    converted.tv_sec = static_cast<decltype(converted.tv_sec)>(nanoseconds / 1000000000ULL);
    converted.tv_nsec = static_cast<long>(nanoseconds % 1000000000ULL);
    *out = converted;
    return time_status::ok;
#else
    (void)clock;
    (void)out;
    return time_status::unavailable;
#endif
}
}

extern "C" time_status cx_clock_getres(native_clock clock, std::timespec* out) noexcept
{
    if (out == nullptr || (clock != native_clock::realtime && clock != native_clock::monotonic))
        return time_status::invalid;
    return read_resolution(clock, out);
}

extern "C" int cx_timespec_getres(std::timespec* out, int base) noexcept
{
    if (out == nullptr || base != TIME_UTC)
        return 0;
    return cx_clock_getres(native_clock::realtime, out) == time_status::ok ? base : 0;
}
}

#if !__STDC_HOSTED__
extern "C" int timespec_getres(std::timespec* out, int base) noexcept
{
    return cx::calendar::cx_timespec_getres(out, base);
}
#endif
