// SPDX-License-Identifier: Apache-2.0
#include <cx/time_utc.hpp>
#include <cassert>
#include <climits>

namespace
{
bool clock_available = true;
unsigned long long clock_nanoseconds = 0;
}

// Deterministic local fixture for cx_time_now.
extern "C" bool cx_time_test_realtime_ns(unsigned long long* out) noexcept
{
	if (!clock_available || out == nullptr)
		return false;
	*out = clock_nanoseconds;
	return true;
}

int main()
{
	using cx::calendar::fields;
	using cx::calendar::time_status;
	fields value{77, 8, 9, 10, 11, 12, 3, 220};
	fields sentinel = value;

	assert(cx::calendar::cx_time_gmtime(0, &value) == time_status::ok);
	assert(value.year == 1970 && value.month == 1 && value.day == 1);
	assert(value.hour == 0 && value.minute == 0 && value.second == 0);
	assert(value.weekday == 4 && value.yearday == 0);

	assert(cx::calendar::cx_time_gmtime(-1, &value) == time_status::ok);
	assert(value.year == 1969 && value.month == 12 && value.day == 31);
	assert(value.hour == 23 && value.minute == 59 && value.second == 59);

	fields leap{2000, 2, 29, 12, 34, 56, 0, 0};
	long long seconds = -7;
	assert(cx::calendar::cx_time_timegm(&leap, &seconds) == time_status::ok);
	fields roundtrip{};
	assert(cx::calendar::cx_time_gmtime(seconds, &roundtrip) == time_status::ok);
	assert(roundtrip.year == 2000 && roundtrip.month == 2 && roundtrip.day == 29);
	assert(roundtrip.hour == 12 && roundtrip.minute == 34 && roundtrip.second == 56);

	value = sentinel;
	assert(cx::calendar::cx_time_gmtime(LLONG_MAX, &value) == time_status::range);
	assert(value.year == sentinel.year && value.month == sentinel.month && value.day == sentinel.day);
	assert(cx::calendar::cx_time_gmtime(0, nullptr) == time_status::invalid);
	assert(cx::calendar::cx_time_timegm(nullptr, &seconds) == time_status::invalid);
	assert(cx::calendar::cx_time_timegm(&leap, nullptr) == time_status::invalid);

	clock_available = true;
	clock_nanoseconds = 1234567890123ULL;
	seconds = -9;
	assert(cx::calendar::cx_time_now(&seconds) == time_status::ok && seconds == 1234);
	clock_available = false;
	seconds = 42;
	assert(cx::calendar::cx_time_now(&seconds) == time_status::unavailable && seconds == 42);
	assert(cx::calendar::cx_time_now(nullptr) == time_status::invalid);

	double difference = 0;
	assert(cx::calendar::cx_time_difference(LLONG_MAX, LLONG_MIN, &difference) == time_status::ok);
	assert(difference > 1.8e19);
	assert(cx::calendar::cx_time_difference(0, 0, nullptr) == time_status::invalid);
	return 0;
}
