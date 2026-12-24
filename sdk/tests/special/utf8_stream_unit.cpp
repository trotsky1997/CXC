// SPDX-License-Identifier: Apache-2.0
#include "cx/utf8_stream.hpp"

static bool same(unsigned a, unsigned b) noexcept { return a == b; }

// Lightweight unit entry point for the repository's special-test harness.
extern "C" bool cx_utf8_stream_unit() noexcept {
	cx_utf8_stream_state s{};
	unsigned out[8]{};
	cx_utf8_stream_reset(&s);
	const char bytes[] = {'A', '\0', static_cast<char>(0xc2), static_cast<char>(0xa2),
		static_cast<char>(0xe2), static_cast<char>(0x82), static_cast<char>(0xac),
		static_cast<char>(0xf0), static_cast<char>(0x9f), static_cast<char>(0x8c), static_cast<char>(0x8d)};
	__SIZE_TYPE__ n = 0;
	for (__SIZE_TYPE__ i = 0; i < sizeof(bytes); ++i) {
		cx_utf8_stream_result r = cx_utf8_stream_feed(&s, bytes + i, 1, out + n, 8 - n);
		if (r.status != CX_UTF8_STREAM_OK && r.status != CX_UTF8_STREAM_NEED_MORE) return false;
		n += r.written;
	}
	if (cx_utf8_stream_finish(&s).status != CX_UTF8_STREAM_OK || n != 5 ||
		!same(out[0], 0x41) || !same(out[1], 0) || !same(out[2], 0xa2) ||
		!same(out[3], 0x20ac) || !same(out[4], 0x1f30d) || s.absolute_offset != sizeof(bytes)) return false;

	cx_utf8_stream_reset(&s);
	const char lead = static_cast<char>(0xe2);
	cx_utf8_stream_result r = cx_utf8_stream_feed(&s, &lead, 1, out, 8);
	if (r.status != CX_UTF8_STREAM_NEED_MORE || r.consumed != 1 || r.offset != 1 ||
		cx_utf8_stream_finish(&s).status != CX_UTF8_STREAM_TRUNCATED ||
		cx_utf8_stream_finish(&s).offset != 0) return false;
	const char bad = 'x';
	r = cx_utf8_stream_feed(&s, &bad, 1, out, 8);
	if (r.status != CX_UTF8_STREAM_INVALID_INPUT || r.consumed != 0 || r.offset != 0) return false;

	cx_utf8_stream_reset(&s);
	const char pair[] = {static_cast<char>(0xc2), static_cast<char>(0xa2)};
	r = cx_utf8_stream_feed(&s, pair, 2, out, 0);
	if (r.status != CX_UTF8_STREAM_OUTPUT_TOO_SMALL || r.consumed != 2 || r.written != 0 ||
		r.offset != 0 || s.count != 2) return false;
	r = cx_utf8_stream_feed(&s, nullptr, 0, out, 1);
	if (r.status != CX_UTF8_STREAM_OK || r.consumed != 0 || r.written != 1 ||
		!same(out[0], 0xa2) || s.count != 0 || s.absolute_offset != 2) return false;
	return cx_utf8_stream_finish(&s).status == CX_UTF8_STREAM_OK;
}

int main() { return cx_utf8_stream_unit() ? 0 : 1; }
