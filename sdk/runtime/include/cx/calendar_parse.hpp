// SPDX-License-Identifier: Apache-2.0
#pragma once

namespace cx::calendar
{
enum class parse_status
{
	ok,
	invalid,
	range
};

// Parses YYYY-MM-DD[T or space]hh:mm:ss[.fraction][Z|z|+hh:mm|-hh:mm].
// The year is exactly four decimal digits (0000..9999). Fractions contain
// one through nine digits and are right-padded to nanoseconds. A missing zone
// means UTC. Numeric offsets allow hours 00..23 and minutes 00..59.
//
// input may be null only when length is zero. consumed is required and receives
// the number of input bytes consumed on success. On invalid syntax it receives
// the index of the first byte that could not satisfy the grammar (or length
// when input ended); on range failure it receives the end of the parsed value.
// Invalid calendar dates, clock fields and numeric zone offsets return range.
// Trailing bytes are left unconsumed. Output values are untouched on failure.
// This function allocates no memory and does not access locale or timezone
// state.
extern "C" parse_status cx_calendar_parse_iso8601(const char* input,
                                                   unsigned long long length,
                                                   long long* unix_seconds,
                                                   unsigned int* nanoseconds,
                                                   unsigned long long* consumed) noexcept;

// Value-returning C++ entrypoint. Fields are zero on failure; consumed still
// reports the failure offset. Uses the same fixed UTC grammar as the C ABI.
struct parse_result {
    parse_status status;
    long long unix_seconds;
    unsigned int nanoseconds;
    unsigned long long consumed;
};
inline parse_result parse_iso8601(const char* input, __SIZE_TYPE__ length) noexcept {
    parse_result result{parse_status::invalid, 0, 0, 0};
    result.status = cx_calendar_parse_iso8601(input, static_cast<unsigned long long>(length),
                                             &result.unix_seconds, &result.nanoseconds, &result.consumed);
    return result;
}
}
