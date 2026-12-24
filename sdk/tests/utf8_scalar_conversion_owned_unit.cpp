// SPDX-License-Identifier: Apache-2.0
#include <cuchar>
#if defined(__has_include)
#if __has_include(<cx/utf8_scalar_conversion.hpp>)
#include <cx/utf8_scalar_conversion.hpp>
#else
#include "../runtime/include/cx/utf8_scalar_conversion.hpp"
#endif
#else
#include "../runtime/include/cx/utf8_scalar_conversion.hpp"
#endif

namespace {

using usize = __SIZE_TYPE__;

static_assert(cx::is_valid_unicode_scalar(U'\0'), "U+0000 is valid");
static_assert(cx::is_valid_unicode_scalar(U'\xD7FF'), "U+D7FF is valid");
static_assert(!cx::is_valid_unicode_scalar(static_cast<char32_t>(0xD800u)), "U+D800 surrogate is invalid");
static_assert(!cx::is_valid_unicode_scalar(static_cast<char32_t>(0xDFFFu)), "U+DFFF surrogate is invalid");
static_assert(cx::is_valid_unicode_scalar(U'\xE000'), "U+E000 is valid");
static_assert(cx::is_valid_unicode_scalar(static_cast<char32_t>(0x10FFFFu)), "U+10FFFF is valid");
static_assert(!cx::is_valid_unicode_scalar(static_cast<char32_t>(0x110000u)), "U+110000 is invalid");
static_assert(cx::utf8_encoded_size(U'A') == 1, "ASCII size");
static_assert(cx::utf8_encoded_size(U'\x07FF') == 2, "2-byte boundary");
static_assert(cx::utf8_encoded_size(U'\x0800') == 3, "3-byte boundary");
static_assert(cx::utf8_encoded_size(static_cast<char32_t>(0x10000u)) == 4, "4-byte boundary");
static_assert(cx::utf8_encoded_size(static_cast<char32_t>(0xD800u)) == 0, "surrogate size");

constexpr char ch(unsigned int v) noexcept
{
	return static_cast<char>(static_cast<unsigned char>(v));
}

bool test_boundary_scalars_roundtrip()
{
	const char32_t scalars[] = {
		static_cast<char32_t>(0x0000u),
		static_cast<char32_t>(0x007Fu),
		static_cast<char32_t>(0x0080u),
		static_cast<char32_t>(0x07FFu),
		static_cast<char32_t>(0x0800u),
		static_cast<char32_t>(0xD7FFu),
		static_cast<char32_t>(0xE000u),
		static_cast<char32_t>(0xFFFDu),
		static_cast<char32_t>(0xFFFFu),
		static_cast<char32_t>(0x10000u),
		static_cast<char32_t>(0x1F600u),
		static_cast<char32_t>(0x10FFFFu),
	};
	const usize count = sizeof(scalars) / sizeof(scalars[0]);

	usize expected_bytes = 0;
	if (cx_char32_utf8_size(scalars, count, &expected_bytes) != CX_UTF8_OK)
		return false;
	if (expected_bytes != 1 + 1 + 2 + 2 + 3 + 3 + 3 + 3 + 3 + 4 + 4 + 4)
		return false;

	char utf8_buf[64] = {};
	usize consumed = 0;
	usize written = 0;
	if (cx::char32_to_utf8(scalars, count, utf8_buf, sizeof(utf8_buf), consumed, written) != CX_UTF8_OK)
		return false;
	if (consumed != count || written != expected_bytes)
		return false;

	usize counted = 0;
	if (cx_utf8_count_scalars(utf8_buf, written, &counted) != CX_UTF8_OK || counted != count)
		return false;

	char32_t decoded[16] = {};
	usize dec_consumed = 0;
	usize dec_written = 0;
	if (cx::utf8_to_char32(utf8_buf, written, decoded, 16, dec_consumed, dec_written) != CX_UTF8_OK)
		return false;
	if (dec_consumed != written || dec_written != count)
		return false;

	for (usize i = 0; i < count; ++i)
	{
		if (decoded[i] != scalars[i])
			return false;
	}
	return true;
}

bool test_streaming_split_across_buffers()
{
	// "A" (1B) + U+00E9 (2B) + U+20AC (3B) + U+1F600 (4B) + "Z" (1B)
	const char stream[] = {
		'A',
		ch(0xC3), ch(0xA9),
		ch(0xE2), ch(0x82), ch(0xAC),
		ch(0xF0), ch(0x9F), ch(0x98), ch(0x80),
		'Z'
	};
	const char32_t expected[] = {
		U'A',
		static_cast<char32_t>(0x00E9u),
		static_cast<char32_t>(0x20ACu),
		static_cast<char32_t>(0x1F600u),
		U'Z'
	};
	const usize stream_len = sizeof(stream);

	// 1 byte at a time
	cx::utf8_decode_state state{};
	char32_t out[8] = {};
	usize total_out = 0;
	for (usize i = 0; i < stream_len; ++i)
	{
		usize c = 0;
		usize w = 0;
		const bool eof = (i + 1 == stream_len);
		if (cx::utf8_to_char32(state, stream + i, 1, out + total_out, 8 - total_out, c, w, eof) != CX_UTF8_OK)
			return false;
		if (c != 1)
			return false;
		total_out += w;
	}
	if (cx_utf8_decode_pending(&state) != 0)
		return false;
	if (cx::utf8_decode_finish(state) != CX_UTF8_OK)
		return false;
	if (total_out != 5)
		return false;
	for (usize i = 0; i < 5; ++i)
	{
		if (out[i] != expected[i])
			return false;
	}

	// Arbitrary multi-byte split: [A, C3] | [A9, E2, 82] | [AC, F0, 9F] | [98, 80, Z]
	cx_utf8_decode_state_reset(&state);
	total_out = 0;
	const usize splits[] = {2, 3, 3, 3};
	const usize expected_pending[] = {1, 2, 2, 0};
	usize pos = 0;
	for (usize k = 0; k < 4; ++k)
	{
		usize c = 0;
		usize w = 0;
		const bool eof = (k == 3);
		if (cx::utf8_to_char32(state, stream + pos, splits[k], out + total_out, 8 - total_out, c, w, eof) != CX_UTF8_OK)
			return false;
		if (c != splits[k])
			return false;
		if (cx_utf8_decode_pending(&state) != expected_pending[k])
			return false;
		pos += c;
		total_out += w;
	}
	if (total_out != 5)
		return false;
	for (usize i = 0; i < 5; ++i)
	{
		if (out[i] != expected[i])
			return false;
	}
	return true;
}

bool test_output_too_small_preserves_partial_bytes()
{
	// Chunk 1 leaves 2 partial bytes [F0, 9F] in decode state.
	const char chunk1[] = {ch(0xF0), ch(0x9F)};
	const char chunk2[] = {ch(0x98), ch(0x80), 'X'};

	cx::utf8_decode_state dec_state{};
	char32_t dec_out[2] = {};
	usize c = 0;
	usize w = 0;
	if (cx::utf8_to_char32(dec_state, chunk1, sizeof(chunk1), dec_out, 0, c, w, false) != CX_UTF8_OK)
		return false;
	if (c != 2 || w != 0 || cx_utf8_decode_pending(&dec_state) != 2)
		return false;

	// Completing chunk arrives with 0 output space: must report OUTPUT_TOO_SMALL
	// and preserve [F0, 9F] in dec_state without consuming chunk2.
	if (cx::utf8_to_char32(dec_state, chunk2, sizeof(chunk2), dec_out, 0, c, w, false) != CX_UTF8_OUTPUT_TOO_SMALL)
		return false;
	if (c != 0 || w != 0 || cx_utf8_decode_pending(&dec_state) != 2)
		return false;
	if (dec_state.bytes[0] != 0xF0u || dec_state.bytes[1] != 0x9Fu)
		return false;

	// Provide capacity 1: decodes U+1F600, stops before 'X' with OUTPUT_TOO_SMALL.
	if (cx::utf8_to_char32(dec_state, chunk2, sizeof(chunk2), dec_out, 1, c, w, false) != CX_UTF8_OUTPUT_TOO_SMALL)
		return false;
	if (c != 2 || w != 1 || dec_out[0] != static_cast<char32_t>(0x1F600u))
		return false;
	if (cx_utf8_decode_pending(&dec_state) != 0)
		return false;

	// Finish remaining 'X'.
	if (cx::utf8_to_char32(dec_state, chunk2 + c, sizeof(chunk2) - c, dec_out + 1, 1, c, w, true) != CX_UTF8_OK)
		return false;
	if (c != 1 || w != 1 || dec_out[1] != U'X')
		return false;

	// One-shot char32_to_utf8 must not write partial UTF-8 bytes on OUTPUT_TOO_SMALL.
	const char32_t enc_in[] = {U'A', static_cast<char32_t>(0x1F600u)};
	char enc_out[3] = {'?', '?', '?'};
	if (cx::char32_to_utf8(enc_in, 2, enc_out, 3, c, w) != CX_UTF8_OUTPUT_TOO_SMALL)
		return false;
	if (c != 1 || w != 1 || enc_out[0] != 'A' || enc_out[1] != '?' || enc_out[2] != '?')
		return false;

	// Streaming char32_to_utf8_stream with 2-byte chunks splits U+1F600 cleanly.
	cx::utf8_encode_state enc_state{};
	char stream_out[8] = {};
	usize total_bytes = 0;
	usize in_pos = 0;
	const char32_t enc_stream_in[] = {static_cast<char32_t>(0x1F600u), U'B'};
	for (int step = 0; step < 4; ++step)
	{
		char small_buf[2] = {};
		const cx_utf8_status st =
			cx::char32_to_utf8(enc_state, enc_stream_in + in_pos, 2 - in_pos, small_buf, 2, c, w);
		for (usize j = 0; j < w; ++j)
			stream_out[total_bytes++] = small_buf[j];
		in_pos += c;
		if (st == CX_UTF8_OK)
			break;
		if (st != CX_UTF8_OUTPUT_TOO_SMALL)
			return false;
	}
	if (in_pos != 2 || cx_utf8_encode_pending(&enc_state) != 0 || total_bytes != 5)
		return false;
	if (stream_out[0] != ch(0xF0) || stream_out[1] != ch(0x9F) || stream_out[2] != ch(0x98) ||
		stream_out[3] != ch(0x80) || stream_out[4] != 'B')
	{
		return false;
	}

	// Streaming flush test with 1-byte buffer.
	cx_utf8_encode_state_reset(&enc_state);
	char one = 0;
	const char32_t euro = static_cast<char32_t>(0x20ACu);
	if (cx::char32_to_utf8(enc_state, &euro, 1, &one, 1, c, w) != CX_UTF8_OUTPUT_TOO_SMALL)
		return false;
	if (c != 1 || w != 1 || one != ch(0xE2) || cx_utf8_encode_pending(&enc_state) != 2)
		return false;
	if (cx::utf8_encode_flush(enc_state, &one, 1, w) != CX_UTF8_OUTPUT_TOO_SMALL || w != 1 || one != ch(0x82))
		return false;
	if (cx::utf8_encode_flush(enc_state, &one, 1, w) != CX_UTF8_OK || w != 1 || one != ch(0xAC))
		return false;
	if (cx_utf8_encode_pending(&enc_state) != 0)
		return false;

	return true;
}

bool test_invalid_sequences_and_recovery()
{
	const char invalid_cases[][4] = {
		{ch(0x80), 0, 0, 0},                    // unexpected continuation
		{ch(0xC0), ch(0x80), 0, 0},             // overlong 2-byte
		{ch(0xC1), ch(0xBF), 0, 0},             // overlong 2-byte
		{ch(0xE0), ch(0x9F), ch(0xBF), 0},      // overlong 3-byte
		{ch(0xED), ch(0xA0), ch(0x80), 0},      // U+D800 surrogate
		{ch(0xED), ch(0xBF), ch(0xBF), 0},      // U+DFFF surrogate
		{ch(0xF0), ch(0x8F), ch(0xBF), ch(0xBF)}, // overlong 4-byte
		{ch(0xF4), ch(0x90), ch(0x80), ch(0x80)}, // U+110000 > max scalar
		{ch(0xF5), ch(0x80), ch(0x80), ch(0x80)}, // invalid lead >= 0xF5
		{ch(0xFF), 0, 0, 0}                     // invalid lead 0xFF
	};
	const usize lens[] = {1, 2, 2, 3, 3, 3, 4, 4, 4, 1};

	for (usize i = 0; i < sizeof(lens) / sizeof(lens[0]); ++i)
	{
		char32_t out[4] = {};
		usize c = 0;
		usize w = 0;
		if (cx::utf8_to_char32(invalid_cases[i], lens[i], out, 4, c, w) != CX_UTF8_INVALID_SEQUENCE)
			return false;
		if (w != 0)
			return false;
	}

	// Primitive decode_scalar distinguishes truncated prefix vs malformed prefix.
	const char truncated_prefix[] = {ch(0xF0), ch(0x9F)};
	char32_t scalar = 0;
	usize step = 99;
	if (cx::decode_utf8_scalar(truncated_prefix, 2, scalar, step) != CX_UTF8_INCOMPLETE_SEQUENCE || step != 0)
		return false;

	const char bad_prefix[] = {ch(0xF0), 'A'};
	if (cx::decode_utf8_scalar(bad_prefix, 2, scalar, step) != CX_UTF8_INVALID_SEQUENCE || step != 1)
		return false;

	// Truncated sequence at EOF preserves partial bytes in state and fails.
	cx::utf8_decode_state state{};
	char32_t out[4] = {};
	usize c = 0;
	usize w = 0;
	if (cx::utf8_to_char32(state, truncated_prefix, 2, out, 4, c, w, true) != CX_UTF8_INVALID_SEQUENCE)
		return false;
	if (c != 2 || w != 0 || cx_utf8_decode_pending(&state) != 2)
		return false;
	if (cx::utf8_decode_finish(state) != CX_UTF8_INVALID_SEQUENCE)
		return false;

	// Interrupted sequence: [E2, 82, 'A'] fails at 'A', preserves [E2, 82],
	// and resetting state lets caller resume cleanly at 'A'.
	cx_utf8_decode_state_reset(&state);
	const char interrupted[] = {ch(0xE2), ch(0x82), 'A'};
	if (cx::utf8_to_char32(state, interrupted, 3, out, 4, c, w, false) != CX_UTF8_INVALID_SEQUENCE)
		return false;
	if (c != 2 || w != 0 || cx_utf8_decode_pending(&state) != 2)
		return false;
	cx_utf8_decode_state_reset(&state);
	if (cx::utf8_to_char32(state, interrupted + c, 3 - c, out, 4, c, w, true) != CX_UTF8_OK)
		return false;
	if (c != 1 || w != 1 || out[0] != U'A')
		return false;

	// Invalid char32_t scalars on encode.
	const char32_t bad_scalars[] = {
		U'A',
		static_cast<char32_t>(0xD800u),
		static_cast<char32_t>(0xDFFFu),
		static_cast<char32_t>(0x110000u)
	};
	char utf8_out[8] = {};
	if (cx::char32_to_utf8(bad_scalars, 4, utf8_out, 8, c, w) != CX_UTF8_INVALID_SEQUENCE)
		return false;
	if (c != 1 || w != 1 || utf8_out[0] != 'A')
		return false;
	if (cx::encode_utf8_scalar(bad_scalars[2], utf8_out, 8, w) != CX_UTF8_INVALID_SEQUENCE || w != 0)
		return false;
	if (cx::encode_utf8_scalar(bad_scalars[3], utf8_out, 8, w) != CX_UTF8_INVALID_SEQUENCE || w != 0)
		return false;

	return true;
}

bool test_arguments_and_empty_slices()
{
	usize c = 99;
	usize w = 99;
	if (cx_utf8_to_char32(nullptr, 0, nullptr, 0, &c, &w) != CX_UTF8_OK || c != 0 || w != 0)
		return false;
	if (cx_char32_to_utf8(nullptr, 0, nullptr, 0, &c, &w) != CX_UTF8_OK || c != 0 || w != 0)
		return false;
	if (cx_utf8_count_scalars(nullptr, 0, &c) != CX_UTF8_OK || c != 0)
		return false;
	if (cx_char32_utf8_size(nullptr, 0, &w) != CX_UTF8_OK || w != 0)
		return false;

	if (cx_utf8_to_char32(nullptr, 1, nullptr, 0, &c, &w) != CX_UTF8_INVALID_ARGUMENT)
		return false;
	char dummy = 'a';
	char32_t dummy32 = U'a';
	if (cx_utf8_to_char32(&dummy, 1, nullptr, 1, &c, &w) != CX_UTF8_INVALID_ARGUMENT)
		return false;
	if (cx_char32_to_utf8(&dummy32, 1, nullptr, 1, &c, &w) != CX_UTF8_INVALID_ARGUMENT)
		return false;
	if (cx_utf8_to_char32_stream(nullptr, &dummy, 1, &dummy32, 1, &c, &w, 1) != CX_UTF8_INVALID_ARGUMENT)
		return false;
	if (cx_char32_to_utf8_stream(nullptr, &dummy32, 1, &dummy, 1, &c, &w) != CX_UTF8_INVALID_ARGUMENT)
		return false;
	if (cx_utf8_decode_finish(nullptr) != CX_UTF8_INVALID_ARGUMENT)
		return false;
	if (cx_utf8_encode_flush(nullptr, &dummy, 1, &w) != CX_UTF8_INVALID_ARGUMENT)
		return false;

	return true;
}

} // namespace

int main()
{
	if (!test_boundary_scalars_roundtrip())
		return 1;
	if (!test_streaming_split_across_buffers())
		return 2;
	if (!test_output_too_small_preserves_partial_bytes())
		return 3;
	if (!test_invalid_sequences_and_recovery())
		return 4;
	if (!test_arguments_and_empty_slices())
		return 5;
	return 0;
}
