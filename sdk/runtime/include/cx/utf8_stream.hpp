// SPDX-License-Identifier: Apache-2.0
#pragma once


// State owns at most one incomplete UTF-8 scalar. absolute_offset counts bytes
// accepted by feed; reset starts a new stream at offset zero.
struct cx_utf8_stream_state {
	unsigned char pending[4];
	unsigned char count;
	unsigned char expected;
	__SIZE_TYPE__ absolute_offset;
};

enum cx_utf8_stream_status : unsigned char {
	CX_UTF8_STREAM_OK = 0,
	CX_UTF8_STREAM_NEED_MORE = 1,
	CX_UTF8_STREAM_INVALID_INPUT = 2,
	CX_UTF8_STREAM_OUTPUT_TOO_SMALL = 3,
	CX_UTF8_STREAM_TRUNCATED = 4
};

struct cx_utf8_stream_result {
	cx_utf8_stream_status status;
	__SIZE_TYPE__ consumed;
	__SIZE_TYPE__ written;
	// Absolute byte offset of the offending or blocked scalar; otherwise the
	// absolute offset after the bytes consumed by this call.
	__SIZE_TYPE__ offset;
};

// Output contains Unicode scalar values, including zero for an encoded NUL.
// A scalar is emitted atomically. If output is full after bytes have been
// accepted into pending, those bytes are reported consumed and pending is
// retained; retry with empty input and available output to emit it.
extern "C" void cx_utf8_stream_reset(cx_utf8_stream_state* state) noexcept;
extern "C" cx_utf8_stream_result cx_utf8_stream_feed(
	cx_utf8_stream_state* state, const char* input, __SIZE_TYPE__ input_bytes,
	unsigned* output, __SIZE_TYPE__ output_capacity) noexcept;
// Returns TRUNCATED and the pending scalar's starting offset when pending is
// nonempty. State is left intact so the caller may inspect/reset it.
extern "C" cx_utf8_stream_result cx_utf8_stream_finish(
	const cx_utf8_stream_state* state) noexcept;
