// SPDX-License-Identifier: Apache-2.0
#include <cx/calendar.hpp>

namespace
{
using i64 = long long;
constexpr i64 seconds_per_day = 86400;
constexpr i64 days_per_era = 146097;
constexpr i64 epoch_day = 719468;
constexpr int min_year = -999999;
constexpr int max_year = 999999;

constexpr bool leap(int year) noexcept
{
	return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

constexpr int month_length(int year, int month) noexcept
{
	constexpr int lengths[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
	return month == 2 && leap(year) ? 29 : lengths[month - 1];
}

// Howard Hinnant's civil calendar mapping, using floor division for negative
// years. The accepted year bound keeps every intermediate comfortably in i64.
i64 days_from_civil(int year, unsigned month, unsigned day) noexcept
{
	year -= month <= 2;
	const i64 era = (year >= 0 ? year : year - 399) / 400;
	const unsigned yoe = static_cast<unsigned>(year - era * 400);
	const unsigned mp = month > 2 ? month - 3 : month + 9;
	const unsigned doy = (153 * mp + 2) / 5 + day - 1;
	const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
	return era * days_per_era + static_cast<i64>(doe) - epoch_day;
}

void civil_from_days(i64 z, int& year, int& month, int& day) noexcept
{
	z += epoch_day;
	const i64 era = (z >= 0 ? z : z - (days_per_era - 1)) / days_per_era;
	const unsigned doe = static_cast<unsigned>(z - era * days_per_era);
	const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	i64 y = static_cast<i64>(yoe) + era * 400;
	const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	const unsigned mp = (5 * doy + 2) / 153;
	day = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
	month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
	y += month <= 2;
	year = static_cast<int>(y);
}
}

namespace cx::calendar
{
extern "C" bool cx_calendar_from_unix(long long seconds, fields* out) noexcept
{
	if (!out)
		return false;
	i64 days = seconds / seconds_per_day;
	i64 remainder = seconds % seconds_per_day;
	if (remainder < 0) { --days; remainder += seconds_per_day; }
	if (days < days_from_civil(min_year, 1, 1) || days > days_from_civil(max_year, 12, 31))
		return false;
	const int within_day = static_cast<int>(remainder);
	fields result{};
	civil_from_days(days, result.year, result.month, result.day);
	if (result.year < min_year || result.year > max_year)
		return false;
	result.hour = within_day / 3600;
	result.minute = (within_day / 60) % 60;
	result.second = within_day % 60;
	result.weekday = static_cast<int>((days + 4) % 7);
	if (result.weekday < 0)
		result.weekday += 7;
	result.yearday = static_cast<int>(days - days_from_civil(result.year, 1, 1));
	*out = result;
	return true;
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
