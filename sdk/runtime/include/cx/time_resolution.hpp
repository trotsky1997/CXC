// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <ctime>
#include <cx/time_utc.hpp>

namespace cx::calendar
{
// Native clocks exposed by the cxlib clock ABI.
enum class native_clock
{
    realtime,
    monotonic
};

// Returns the native clock resolution as a normalized timespec.
// On failure, *out is untouched.
extern "C" time_status cx_clock_getres(native_clock clock, std::timespec* out) noexcept;

// C23 timespec_getres semantics. Returns the time base on success and zero
// on failure. Currently TIME_UTC is the supported standard time base.
// On failure, *out is untouched.
extern "C" int cx_timespec_getres(std::timespec* out, int base) noexcept;
}

#if !__STDC_HOSTED__
extern "C" int timespec_getres(std::timespec* out, int base) noexcept;
#endif
