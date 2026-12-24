// SPDX-License-Identifier: Apache-2.0
#pragma once

// Pure UTC calendar conversion. This structure is owned by cxlib and does not
// share the layout or ABI of a hosted struct tm.
namespace cx::calendar
{
struct fields
{
	int year;       // Gregorian year, including year zero
	int month;      // 1..12
	int day;        // 1..31, constrained by month and year
	int hour;       // 0..23
	int minute;     // 0..59
	int second;     // 0..59; leap seconds are not represented
	int weekday;    // Sunday=0 .. Saturday=6
	int yearday;    // January 1=0 .. December 31=365
};

// Supported years are -999999..999999. On failure, the output is untouched.
// Return true only when the entire signed Unix-second range is representable.
extern "C" bool cx_calendar_from_unix(long long seconds, fields* out) noexcept;
extern "C" bool cx_calendar_to_unix(const fields* value, long long* out) noexcept;
}
