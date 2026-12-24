// SPDX-License-Identifier: Apache-2.0
#include <cx/time_utc.hpp>
#include <cx/clocks.hpp>

namespace cx::calendar
{
extern "C" time_status cx_time_now(long long* unix_seconds) noexcept
{
	if (unix_seconds == nullptr)
		return time_status::invalid;

	unsigned long long nanoseconds = 0;
	if (!cxcrt_realtime_ns(&nanoseconds))
		return time_status::unavailable;

	const unsigned long long seconds = nanoseconds / 1000000000ULL;
	if (seconds > 0x7fffffffffffffffULL)
		return time_status::range;

	*unix_seconds = static_cast<long long>(seconds);
	return time_status::ok;
}

extern "C" time_status cx_time_gmtime(long long unix_seconds, fields* out) noexcept
{
	if (out == nullptr)
		return time_status::invalid;
	fields converted{};
	if (!cx_calendar_from_unix(unix_seconds, &converted))
		return time_status::range;
	*out = converted;
	return time_status::ok;
}

extern "C" time_status cx_time_timegm(const fields* value, long long* out) noexcept
{
	if (value == nullptr || out == nullptr)
		return time_status::invalid;
	long long converted = 0;
	if (!cx_calendar_to_unix(value, &converted))
		return time_status::range;
	*out = converted;
	return time_status::ok;
}

extern "C" time_status cx_time_difference(long long newer,
                                           long long older,
                                           double* out) noexcept
{
	if (out == nullptr)
		return time_status::invalid;
	const double difference = static_cast<double>(newer) - static_cast<double>(older);
	*out = difference;
	return time_status::ok;
}
}
