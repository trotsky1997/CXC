// SPDX-License-Identifier: Apache-2.0
#include <cx/calendar_format.hpp>

namespace
{
constexpr const char* weekdays_short[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
constexpr const char* weekdays_long[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
constexpr const char* months_short[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
constexpr const char* months_long[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};

struct writer
{
	char* out;
	unsigned long long capacity;
	unsigned long long length = 0;
	bool overflow = false;

	void put(char c) noexcept
	{
		if (length == ~0ULL) { overflow = true; return; }
		if (out && capacity && length < capacity - 1) out[length] = c;
		++length;
	}
	void text(const char* s) noexcept { while (*s) put(*s++); }
	void number(unsigned value, unsigned width) noexcept
	{
		char digits[16]; unsigned n = 0;
		do { digits[n++] = static_cast<char>('0' + value % 10); value /= 10; } while (value && n < sizeof(digits));
		while (n < width && n < sizeof(digits)) digits[n++] = '0';
		while (n) put(digits[--n]);
	}
	void year(int y) noexcept
	{
		if (y < 0) { put('-'); number(static_cast<unsigned>(-y), 4); }
		else number(static_cast<unsigned>(y), 4);
	}
};
}

namespace cx::calendar
{
extern "C" format_status cx_calendar_format_utc(const fields* value, const char* format,
 char* out, unsigned long long capacity, unsigned long long* required) noexcept
{
	if (required) *required = 0;
	if (!value || !format || (!out && capacity != 0) || (out && capacity == 0)) return format_status::invalid;
	if (out) out[0] = '\0';
	long long seconds;
	fields checked{};
	if (!cx_calendar_to_unix(value, &seconds) || !cx_calendar_from_unix(seconds, &checked) ||
	    checked.year != value->year || checked.month != value->month || checked.day != value->day ||
	    checked.hour != value->hour || checked.minute != value->minute || checked.second != value->second)
		return format_status::invalid;
	writer w{out, capacity};
	for (const char* p = format; *p; ++p)
	{
		if (*p != '%') { w.put(*p); continue; }
		const char d = *++p;
		if (!d) return format_status::invalid;
		switch (d) {
		case '%': w.put('%'); break; case 'Y': w.year(value->year); break;
		case 'm': w.number(value->month, 2); break; case 'd': w.number(value->day, 2); break;
		case 'H': w.number(value->hour, 2); break; case 'M': w.number(value->minute, 2); break;
		case 'S': w.number(value->second, 2); break;
		case 'F': w.year(value->year); w.put('-'); w.number(value->month, 2); w.put('-'); w.number(value->day, 2); break;
		case 'T': w.number(value->hour, 2); w.put(':'); w.number(value->minute, 2); w.put(':'); w.number(value->second, 2); break;
		case 'R': w.number(value->hour, 2); w.put(':'); w.number(value->minute, 2); break;
		case 'j': w.number(static_cast<unsigned>(checked.yearday + 1), 3); break;
		case 'w': w.number(static_cast<unsigned>((seconds / 86400 - (seconds % 86400 < 0)) % 7 + 4 + 7) % 7, 1); break;
		case 'u': w.number(static_cast<unsigned>(checked.weekday == 0 ? 7 : checked.weekday), 1); break;
		case 'a': w.text(weekdays_short[checked.weekday]); break; case 'A': w.text(weekdays_long[checked.weekday]); break;
		case 'b': w.text(months_short[value->month - 1]); break; case 'B': w.text(months_long[value->month - 1]); break;
		case 'z': w.text("+0000"); break; case 'Z': w.text("UTC"); break;
		default: if (required) *required = w.length; return format_status::unsupported;
		}
	}
	if (w.overflow) return format_status::invalid;
	if (required) *required = w.length;
	if (out && capacity) out[w.length < capacity ? w.length : capacity - 1] = '\0';
	return out && w.length >= capacity ? format_status::short_buffer : format_status::ok;
}
}
