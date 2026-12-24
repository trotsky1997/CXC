// SPDX-License-Identifier: Apache-2.0
#include <cx/calendar_parse.hpp>
#include <cx/calendar.hpp>

namespace cx::calendar
{
namespace
{
bool digit(const char* s, unsigned long long n, unsigned long long i, int& out) noexcept
{
	if (i >= n || s[i] < '0' || s[i] > '9')
		return false;
	out = s[i] - '0';
	return true;
}

bool number(const char* s, unsigned long long n, unsigned long long& i,
            unsigned count, int& out) noexcept
{
	int value = 0;
	for (unsigned k = 0; k < count; ++k)
	{
		int d;
		if (!digit(s, n, i, d))
			return false;
		value = value * 10 + d;
		++i;
	}
	out = value;
	return true;
}
}

extern "C" parse_status cx_calendar_parse_iso8601(const char* input,
                                                   unsigned long long length,
                                                   long long* unix_seconds,
                                                   unsigned int* nanoseconds,
                                                   unsigned long long* consumed) noexcept
{
	if (consumed)
		*consumed = 0;
	if (!input || !unix_seconds || !nanoseconds || !consumed)
		return parse_status::invalid;

	unsigned long long i = 0;
	fields f{};
	if (!number(input, length, i, 4, f.year)) { *consumed = i; return parse_status::invalid; }
	if (i >= length || input[i] != '-') { *consumed = i; return parse_status::invalid; }
	++i;
	if (!number(input, length, i, 2, f.month)) { *consumed = i; return parse_status::invalid; }
	if (i >= length || input[i] != '-') { *consumed = i; return parse_status::invalid; }
	++i;
	if (!number(input, length, i, 2, f.day)) { *consumed = i; return parse_status::invalid; }
	if (i >= length || (input[i] != 'T' && input[i] != ' ')) { *consumed = i; return parse_status::invalid; }
	++i;
	if (!number(input, length, i, 2, f.hour)) { *consumed = i; return parse_status::invalid; }
	if (i >= length || input[i] != ':') { *consumed = i; return parse_status::invalid; }
	++i;
	if (!number(input, length, i, 2, f.minute)) { *consumed = i; return parse_status::invalid; }
	if (i >= length || input[i] != ':') { *consumed = i; return parse_status::invalid; }
	++i;
	if (!number(input, length, i, 2, f.second)) { *consumed = i; return parse_status::invalid; }

	unsigned int ns = 0;
	if (i < length && input[i] == '.')
	{
		++i;
		unsigned digits = 0;
		while (i < length && input[i] >= '0' && input[i] <= '9')
		{
			if (digits == 9) { *consumed = i; return parse_status::invalid; }
			ns = ns * 10 + static_cast<unsigned int>(input[i] - '0');
			++digits;
			++i;
		}
		if (digits == 0) { *consumed = i; return parse_status::invalid; }
		while (digits++ < 9)
			ns *= 10;
	}

	int offset_sign = 0;
	int offset_hour = 0;
	int offset_minute = 0;
	if (i < length && (input[i] == 'Z' || input[i] == 'z'))
		++i;
	else if (i < length && (input[i] == '+' || input[i] == '-'))
	{
		offset_sign = input[i] == '+' ? 1 : -1;
		++i;
		if (!number(input, length, i, 2, offset_hour)) { *consumed = i; return parse_status::invalid; }
		if (i >= length || input[i] != ':') { *consumed = i; return parse_status::invalid; }
		++i;
		if (!number(input, length, i, 2, offset_minute)) { *consumed = i; return parse_status::invalid; }
		if (offset_hour > 23 || offset_minute > 59)
		{
			*consumed = i;
			return parse_status::range;
		}
	}
	*consumed = i;

	long long local_seconds;
	if (!cx_calendar_to_unix(&f, &local_seconds))
		return parse_status::range;
	const long long offset = static_cast<long long>(offset_sign) *
	                         (static_cast<long long>(offset_hour) * 3600 + offset_minute * 60);
	if ((offset > 0 && local_seconds < (-9223372036854775807LL - 1) + offset) ||
	    (offset < 0 && local_seconds > 9223372036854775807LL + offset))
		return parse_status::range;
	const long long utc_seconds = local_seconds - offset;
	*unix_seconds = utc_seconds;
	*nanoseconds = ns;
	return parse_status::ok;
}
}
