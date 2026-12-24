// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cx/calendar.hpp>

namespace cx::calendar
{
enum class time_status
{
	ok,
	invalid,
	unavailable,
	range
};

// Uses the cxlib realtime clock. On failure, output is untouched.
extern "C" time_status cx_time_now(long long* unix_seconds) noexcept;

// Convert through cxlib's UTC calendar implementation. On failure, output is
// untouched.
extern "C" time_status cx_time_gmtime(long long unix_seconds, fields* out) noexcept;
extern "C" time_status cx_time_timegm(const fields* value, long long* out) noexcept;

// Stores newer - older as seconds without signed integer subtraction overflow.
// On failure, output is untouched.
extern "C" time_status cx_time_difference(long long newer,
                                           long long older,
                                           double* out) noexcept;
}
