// SPDX-License-Identifier: Apache-2.0
#include "cx/utf8_stream.hpp"
#include "cx/utf8.hpp"

extern "C" void cx_utf8_stream_reset(cx_utf8_stream_state* state) noexcept {
	if (!state) return;
	state->pending[0] = state->pending[1] = state->pending[2] = state->pending[3] = 0;
	state->count = 0;
	state->expected = 0;
	state->absolute_offset = 0;
}

static unsigned char cx_utf8_stream_width(unsigned char b) noexcept {
	if (b <= 0x7f) return 1;
	if (b >= 0xc2 && b <= 0xdf) return 2;
	if (b >= 0xe0 && b <= 0xef) return 3;
	if (b >= 0xf0 && b <= 0xf4) return 4;
	return 0;
}

extern "C" cx_utf8_stream_result cx_utf8_stream_feed(
	cx_utf8_stream_state* state, const char* input, __SIZE_TYPE__ input_bytes,
	unsigned* output, __SIZE_TYPE__ output_capacity) noexcept {
	cx_utf8_stream_result r{CX_UTF8_STREAM_OK, 0, 0, 0};
	if (!state || (!input && input_bytes) || (!output && output_capacity)) {
		r.status = CX_UTF8_STREAM_INVALID_INPUT;
		r.offset = state ? state->absolute_offset : 0;
		return r;
	}

	while (r.consumed < input_bytes || state->count) {
		if (!state->count) {
			const unsigned char first = static_cast<unsigned char>(input[r.consumed]);
			const unsigned char width = cx_utf8_stream_width(first);
			if (!width) {
				r.status = CX_UTF8_STREAM_INVALID_INPUT;
				r.offset = state->absolute_offset;
				return r;
			}
			state->expected = width;
		}

		// Validate continuation shape as soon as each byte is available, so a
		// malformed continuation cannot be mistaken for an incomplete prefix.
		if (state->count && state->count < state->expected && r.consumed < input_bytes) {
			const unsigned char b = static_cast<unsigned char>(input[r.consumed]);
			if ((b & 0xc0) != 0x80) {
				r.status = CX_UTF8_STREAM_INVALID_INPUT;
				r.offset = state->absolute_offset - state->count;
				return r;
			}
		}
		while (state->count < state->expected && r.consumed < input_bytes) {
			state->pending[state->count++] = static_cast<unsigned char>(input[r.consumed++]);
			++state->absolute_offset;
		}
		if (state->count < state->expected) {
			r.status = CX_UTF8_STREAM_NEED_MORE;
			r.offset = state->absolute_offset;
			return r;
		}

		unsigned scalar = 0;
		const cx_utf_result decoded = cx_utf8_decode_one(
			reinterpret_cast<const char*>(state->pending), state->count, &scalar);
		if (decoded.status != CX_UTF_OK || decoded.consumed != state->count) {
			r.status = CX_UTF8_STREAM_INVALID_INPUT;
			r.offset = state->absolute_offset - state->count;
			return r;
		}
		if (r.written == output_capacity) {
			r.status = CX_UTF8_STREAM_OUTPUT_TOO_SMALL;
			r.offset = state->absolute_offset - state->count;
			return r;
		}
		output[r.written++] = scalar;
		state->count = 0;
		state->expected = 0;
	}
	r.offset = state->absolute_offset;
	return r;
}

extern "C" cx_utf8_stream_result cx_utf8_stream_finish(
	const cx_utf8_stream_state* state) noexcept {
	cx_utf8_stream_result r{CX_UTF8_STREAM_OK, 0, 0, state ? state->absolute_offset : 0};
	if (!state) {
		r.status = CX_UTF8_STREAM_INVALID_INPUT;
		return r;
	}
	if (state->count) {
		r.status = CX_UTF8_STREAM_TRUNCATED;
		r.offset = state->absolute_offset - state->count;
	}
	return r;
}
