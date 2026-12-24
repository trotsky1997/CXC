// SPDX-License-Identifier: Apache-2.0
#include <ctime>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace cx::calendar;
int main() {
    auto r = parse_iso8601("1970-01-01T00:00:00Ztail", 24);
    expect(r.status == parse_status::ok && r.unix_seconds == 0 && r.nanoseconds == 0 && r.consumed == 20);
    r = parse_iso8601("1970-01-01T00:00:00-01:30", 25);
    expect(r.status == parse_status::ok && r.unix_seconds == 5400 && r.consumed == 25);
    r = parse_iso8601("1970-01-01T00:00:00+01:30", 25);
    expect(r.status == parse_status::ok && r.unix_seconds == -5400);
    const char fraction[] = "2000-02-29 12:34:56.1234+02:30";
    r = parse_iso8601(fraction, sizeof(fraction)-1);
    auto expected = parse_iso8601("2000-02-29T10:04:56Z", 20);
    expect(r.status == parse_status::ok && r.unix_seconds == expected.unix_seconds &&
           r.nanoseconds == 123400000 && r.consumed == sizeof(fraction)-1);
    r = parse_iso8601("1970-01-01T00:00:00.000000001z", 30);
    expect(r.status == parse_status::ok && r.unix_seconds == 0 && r.nanoseconds == 1);
    expect(parse_iso8601("0000-02-29T00:00:00Z", 20).status == parse_status::ok);
    expect(parse_iso8601("1900-02-29T00:00:00Z", 20).status == parse_status::range);
    expect(parse_iso8601("2024-13-01T00:00:00Z", 20).status == parse_status::range);
    expect(parse_iso8601("2024-01-01T24:00:00Z", 20).status == parse_status::range);
    expect(parse_iso8601("2024-01-01T00:00:60Z", 20).status == parse_status::range);
    expect(parse_iso8601("2024-01-01T00:00:00+24:00", 25).status == parse_status::range);
    expect(parse_iso8601("2024-01-01T00:00:00+00:60", 25).status == parse_status::range);
    r = parse_iso8601("2024-01-01T00:00:00.1234567890Z", 31);
    expect(r.status == parse_status::invalid && r.consumed == 29);
    r = parse_iso8601("2024-01-01T00:00:00.", 20);
    expect(r.status == parse_status::invalid && r.consumed == 20);
    r = parse_iso8601("2024-01-01T00:00:00+", 20);
    expect(r.status == parse_status::invalid && r.consumed == 20);
    long long seconds = 123;
    unsigned ns = 456;
    unsigned long long consumed = 99;
    expect(cx_calendar_parse_iso8601("2024-02-30T00:00:00Z", 20, &seconds, &ns, &consumed) == parse_status::range);
    expect(seconds == 123 && ns == 456 && consumed == 20);
    expect(cx_calendar_parse_iso8601(nullptr, 0, &seconds, &ns, &consumed) == parse_status::invalid && consumed == 0);
    expect(seconds == 123 && ns == 456);
    return finish();
}
