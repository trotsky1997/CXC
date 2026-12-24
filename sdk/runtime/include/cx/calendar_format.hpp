// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cx/calendar.hpp>

namespace cx::calendar
{
enum class format_status
{
	ok,
	short_buffer,
	invalid,
	unsupported
};

// Formats value in deterministic C-locale UTC. Supported directives are
// %Y %m %d %H %M %S %F %T %R %j %w %u %a %A %b %B %z %Z and %%.
// required, when non-null, receives the number of output bytes excluding the
// terminator. A null out with capacity zero performs a length query and returns
// ok. Otherwise out must be non-null and capacity must be positive. The output
// is always terminated when capacity is positive; on short_buffer it contains
// the longest complete prefix that fits. Invalid input and unsupported
// directives leave the output empty when possible. The function allocates no
// memory and does not access locale or timezone globals.
extern "C" format_status cx_calendar_format_utc(const fields* value,
                                                 const char* format,
                                                 char* out,
                                                 unsigned long long capacity,
                                                 unsigned long long* required) noexcept;
}
