// SPDX-License-Identifier: Apache-2.0
#include <cx/calendar_format.hpp>

int main()
{
	using namespace cx::calendar;
	fields epoch{1970, 1, 1, 0, 0, 0, 0, 0};
	char out[64]; unsigned long long required = 0;
	if (cx_calendar_format_utc(&epoch, "%F %T %a %j %w %u %z %Z %%", out, sizeof(out), &required) != format_status::ok) return 1;
	if (required == 0 || out[0] != '1' || out[4] != '-') return 2;
	fields leap{2000, 2, 29, 12, 34, 56, 0, 0};
	if (cx_calendar_format_utc(&leap, "%F", out, sizeof(out), nullptr) != format_status::ok || out[5] != '0') return 3;
	fields negative{-1, 1, 1, 0, 0, 0, 0, 0};
	if (cx_calendar_format_utc(&negative, "%Y", out, sizeof(out), nullptr) != format_status::ok || out[0] != '-') return 4;
	if (cx_calendar_format_utc(&epoch, "%F", out, 2, &required) != format_status::short_buffer || out[1] != '\0') return 5;
	if (cx_calendar_format_utc(&epoch, "%F", nullptr, 0, &required) != format_status::ok || required != 10) return 6;
	fields bad{2023, 2, 29, 0, 0, 0, 0, 0};
	if (cx_calendar_format_utc(&bad, "%F", out, sizeof(out), nullptr) != format_status::invalid) return 7;
	if (cx_calendar_format_utc(&epoch, "%Q", out, sizeof(out), nullptr) != format_status::unsupported) return 8;
	if (cx_calendar_format_utc(nullptr, "%F", out, sizeof(out), nullptr) != format_status::invalid) return 9;
	if (cx_calendar_format_utc(&epoch, nullptr, out, sizeof(out), nullptr) != format_status::invalid) return 10;
	return 0;
}
