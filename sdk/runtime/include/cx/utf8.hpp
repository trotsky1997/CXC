// SPDX-License-Identifier: Apache-2.0
#pragma once


// Counts are bytes for UTF-8 and 16-bit code units for UTF-16. All input and
// output ranges are explicit; these functions never scan for a NUL terminator.
enum cx_utf_status : unsigned char {
	CX_UTF_OK = 0,
	CX_UTF_INVALID_INPUT = 1,
	CX_UTF_OUTPUT_TOO_SMALL = 2
};

struct cx_utf_result {
	cx_utf_status status;
	__SIZE_TYPE__ consumed;
	__SIZE_TYPE__ written;
	__SIZE_TYPE__ required;
};

// Decode one UTF-8 scalar. On success, consumed is 1..4 and scalar is set.
// On invalid or truncated input, consumed and scalar are zero.
extern "C" cx_utf_result cx_utf8_decode_one(const char* input, __SIZE_TYPE__ input_bytes,
                                             unsigned* scalar) noexcept;

// Convert the complete supplied range. On invalid input, consumed/written
// identify the valid prefix and required is its UTF-16/UTF-8 size. On a short
// output range, no part of the next scalar is written; required is the full
// output size for the valid input and consumed is input_bytes.
extern "C" cx_utf_result cx_utf8_to_utf16(const char* input, __SIZE_TYPE__ input_bytes,
                                          unsigned short* output, __SIZE_TYPE__ output_units) noexcept;
extern "C" cx_utf_result cx_utf16_to_utf8(const unsigned short* input, __SIZE_TYPE__ input_units,
                                          char* output, __SIZE_TYPE__ output_bytes) noexcept;
