// SPDX-License-Identifier: Apache-2.0
// Unit tests for the standalone libc value and conversion interfaces.
#include <cx/cstdlib.hpp>
#include <cx/errno.hpp>
#include <cx/utf8.hpp>
#include <cx/calendar.hpp>
#include <cx/clocks.hpp>
#include <cx/error_text.hpp>
#include <cx/random_c.hpp>

#define REQUIRE(condition) do { if (!(condition)) return __LINE__; } while (false)

namespace {
bool same_text(const char* left, const char* right) {
    while (*left && *left == *right) { ++left; ++right; }
    return *left == *right;
}

int integer_conversion() {
    char* end = nullptr;
    const char no_number[] = "word";
    *cx_errno_location() = 19;
    REQUIRE(strtol(no_number, &end, 10) == 0);
    REQUIRE(end == no_number);
    REQUIRE(*cx_errno_location() == 19);
    const char bad_base[] = "42";
    REQUIRE(strtol(bad_base, &end, 1) == 0);
    REQUIRE(end == bad_base);
    REQUIRE(*cx_errno_location() == CX_EINVAL);
    *cx_errno_location() = 17;
    REQUIRE(strtol(" \t-17rest", &end, 10) == -17);
    REQUIRE(same_text(end, "rest"));
    REQUIRE(*cx_errno_location() == 17);
    REQUIRE(strtol("0xff!", &end, 0) == 255 && *end == '!');
    REQUIRE(strtol("0b101!", &end, 0) == 5 && *end == '!');
    REQUIRE(strtol("077", &end, 0) == 63 && *end == 0);
    *cx_errno_location() = 0;
    REQUIRE(strtoll("-9223372036854775808", &end, 10) == (-__LONG_LONG_MAX__ - 1LL));
    REQUIRE(*end == 0 && *cx_errno_location() == 0);
    REQUIRE(strtoll("9223372036854775808tail", &end, 10) == __LONG_LONG_MAX__);
    REQUIRE(same_text(end, "tail") && *cx_errno_location() == CX_ERANGE);
    *cx_errno_location() = 0;
    REQUIRE(strtoull("-1", &end, 10) == static_cast<unsigned long long>(-1));
    REQUIRE(*end == 0 && *cx_errno_location() == 0);
    REQUIRE(strtoull("18446744073709551616", &end, 10) == static_cast<unsigned long long>(-1));
    REQUIRE(*end == 0 && *cx_errno_location() == CX_ERANGE);
    const char* minimum = sizeof(long) == 4 ? "-2147483648" : "-9223372036854775808";
    *cx_errno_location() = 0;
    REQUIRE(strtol(minimum, &end, 10) == (-__LONG_MAX__ - 1L));
    REQUIRE(*end == 0 && *cx_errno_location() == 0);
    REQUIRE(cxcrt_errno_location() == cx_errno_location());
    return 0;
}

int unicode_conversion() {
    const char embedded[] = {'A', 0, 'B'};
    unsigned short wide[8] = {};
    auto converted = cx_utf8_to_utf16(embedded, 3, wide, 8);
    REQUIRE(converted.status == CX_UTF_OK && converted.written == 3 && converted.required == 3);
    REQUIRE(wide[0] == 'A' && wide[1] == 0 && wide[2] == 'B');
    const char supplementary[] = {char(0xf0), char(0x9f), char(0x98), char(0x80)};
    converted = cx_utf8_to_utf16(supplementary, 4, wide, 8);
    REQUIRE(converted.status == CX_UTF_OK && converted.written == 2);
    REQUIRE(wide[0] == 0xd83d && wide[1] == 0xde00);
    char bytes[8] = {};
    auto back = cx_utf16_to_utf8(wide, 2, bytes, 8);
    REQUIRE(back.status == CX_UTF_OK && back.written == 4);
    for (unsigned i = 0; i < 4; ++i) REQUIRE(bytes[i] == supplementary[i]);
    wide[0] = 0xaaaa;
    converted = cx_utf8_to_utf16(supplementary, 4, wide, 1);
    REQUIRE(converted.status == CX_UTF_OUTPUT_TOO_SMALL && converted.consumed == 4);
    REQUIRE(converted.written == 0 && converted.required == 2 && wide[0] == 0xaaaa);
    const char overlong[] = {char(0xc0), char(0xaf)};
    unsigned scalar = 99;
    converted = cx_utf8_decode_one(overlong, 2, &scalar);
    REQUIRE(converted.status == CX_UTF_INVALID_INPUT && converted.consumed == 0 && scalar == 0);
    const char surrogate[] = {char(0xed), char(0xa0), char(0x80)};
    REQUIRE(cx_utf8_decode_one(surrogate, 3, &scalar).status == CX_UTF_INVALID_INPUT);
    const char truncated[] = {char(0xe2), char(0x82)};
    REQUIRE(cx_utf8_decode_one(truncated, 2, &scalar).status == CX_UTF_INVALID_INPUT);
    const unsigned short unmatched[] = {0xdc00};
    REQUIRE(cx_utf16_to_utf8(unmatched, 1, bytes, 8).status == CX_UTF_INVALID_INPUT);
    REQUIRE(cx_utf8_to_utf16(nullptr, 0, nullptr, 0).status == CX_UTF_OK);
    REQUIRE(cx_utf8_to_utf16(nullptr, 1, wide, 8).status == CX_UTF_INVALID_INPUT);
    return 0;
}

int calendar_values() {
    using namespace cx::calendar;
    fields epoch{};
    REQUIRE(cx_calendar_from_unix(0, &epoch));
    REQUIRE(epoch.year == 1970 && epoch.month == 1 && epoch.day == 1);
    REQUIRE(epoch.weekday == 4 && epoch.yearday == 0);
    fields before{};
    REQUIRE(cx_calendar_from_unix(-1, &before));
    REQUIRE(before.year == 1969 && before.month == 12 && before.day == 31);
    REQUIRE(before.hour == 23 && before.minute == 59 && before.second == 59);
    long long seconds = 0;
    REQUIRE(cx_calendar_to_unix(&before, &seconds) && seconds == -1);
    fields leap{2000, 2, 29, 12, 34, 56, 0, 0};
    REQUIRE(cx_calendar_to_unix(&leap, &seconds));
    fields result{};
    REQUIRE(cx_calendar_from_unix(seconds, &result));
    REQUIRE(result.year == 2000 && result.month == 2 && result.day == 29);
    REQUIRE(result.hour == 12 && result.minute == 34 && result.second == 56 && result.yearday == 59);
    fields invalid{2100, 2, 29, 0, 0, 0, 0, 0};
    seconds = 42;
    REQUIRE(!cx_calendar_to_unix(&invalid, &seconds) && seconds == 42);
    REQUIRE(!cx_calendar_from_unix(0, nullptr));
    return 0;
}

int errors_and_random() {
    REQUIRE(same_text(cx_strerror(987654), "Unknown error"));
    REQUIRE(cx_errno_from_os(2) == CX_ENOENT);
    REQUIRE(cx_errno_from_os(999999) == CX_EIO);
    REQUIRE(cx_errno_from_os(0) == 0);
    srand(37);
    const int first = rand(), second = rand();
    REQUIRE(first >= 0 && first <= RAND_MAX && second >= 0 && second <= RAND_MAX);
    srand(37);
    REQUIRE(rand() == first && rand() == second);
    REQUIRE(!cxcrt_realtime_ns(nullptr) && !cxcrt_monotonic_ns(nullptr));
    return 0;
}
}

int main() {
    if (int error = integer_conversion()) return error;
    if (int error = unicode_conversion()) return error;
    if (int error = calendar_values()) return error;
    return errors_and_random();
}
