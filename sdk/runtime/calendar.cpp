// SPDX-License-Identifier: Apache-2.0
#include <cx/calendar.hpp>

#include "calendar_math.hpp"

namespace cx::calendar
{
using cxc_native_calendar::i64;
using cxc_native_calendar::seconds_per_day;
using cxc_native_calendar::min_year;
using cxc_native_calendar::max_year;
using cxc_native_calendar::month_length;
using cxc_native_calendar::days_from_civil;
extern "C" bool cx_calendar_from_unix(long long seconds, fields* out) noexcept
{
    return cxc_native_calendar::from_unix(seconds,out);
}

extern "C" bool cx_calendar_to_unix(const fields* value, long long* out) noexcept
{
	if (!value || !out || value->year < min_year || value->year > max_year ||
	    value->month < 1 || value->month > 12 || value->day < 1 ||
	    value->day > month_length(value->year, value->month) ||
	    value->hour < 0 || value->hour > 23 || value->minute < 0 || value->minute > 59 ||
	    value->second < 0 || value->second > 59)
		return false;
	const i64 days = days_from_civil(value->year, static_cast<unsigned>(value->month),
	                                 static_cast<unsigned>(value->day));
	const i64 day_seconds = static_cast<i64>(value->hour) * 3600 + value->minute * 60 + value->second;
	i64 base;
	i64 result;
	if (__builtin_mul_overflow(days, seconds_per_day, &base) ||
	    __builtin_add_overflow(base, day_seconds, &result))
		return false;
	*out = result;
	return true;
}
}
