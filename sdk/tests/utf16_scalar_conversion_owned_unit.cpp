// SPDX-License-Identifier: Apache-2.0
#include <cuchar>

#include <cstddef>

namespace {

#define CX_TEST_CHECK(cond) \
	do \
	{ \
		if (!(cond)) \
			return false; \
	} while (false)

bool test_scalar_predicates_and_boundaries()
{
	CX_TEST_CHECK(cx::is_valid_utf16_scalar(static_cast<char32_t>(0x0000u)));
	CX_TEST_CHECK(cx::is_valid_utf16_scalar(static_cast<char32_t>(0xD7FFu)));
	CX_TEST_CHECK(!cx::is_valid_utf16_scalar(static_cast<char32_t>(0xD800u)));
	CX_TEST_CHECK(!cx::is_valid_utf16_scalar(static_cast<char32_t>(0xDBFFu)));
	CX_TEST_CHECK(!cx::is_valid_utf16_scalar(static_cast<char32_t>(0xDC00u)));
	CX_TEST_CHECK(!cx::is_valid_utf16_scalar(static_cast<char32_t>(0xDFFFu)));
	CX_TEST_CHECK(cx::is_valid_utf16_scalar(static_cast<char32_t>(0xE000u)));
	CX_TEST_CHECK(cx::is_valid_utf16_scalar(static_cast<char32_t>(0xFFFFu)));
	CX_TEST_CHECK(cx::is_valid_utf16_scalar(static_cast<char32_t>(0x10000u)));
	CX_TEST_CHECK(cx::is_valid_utf16_scalar(static_cast<char32_t>(0x10FFFFu)));
	CX_TEST_CHECK(!cx::is_valid_utf16_scalar(static_cast<char32_t>(0x110000u)));

	CX_TEST_CHECK(cx::utf16_encoded_size(static_cast<char32_t>(0x0000u)) == 1);
	CX_TEST_CHECK(cx::utf16_encoded_size(static_cast<char32_t>(0xD7FFu)) == 1);
	CX_TEST_CHECK(cx::utf16_encoded_size(static_cast<char32_t>(0xE000u)) == 1);
	CX_TEST_CHECK(cx::utf16_encoded_size(static_cast<char32_t>(0xFFFFu)) == 1);
	CX_TEST_CHECK(cx::utf16_encoded_size(static_cast<char32_t>(0x10000u)) == 2);
	CX_TEST_CHECK(cx::utf16_encoded_size(static_cast<char32_t>(0x10FFFFu)) == 2);
	CX_TEST_CHECK(cx::utf16_encoded_size(static_cast<char32_t>(0xD800u)) == 0);
	CX_TEST_CHECK(cx::utf16_encoded_size(static_cast<char32_t>(0x110000u)) == 0);

	CX_TEST_CHECK(!cx::is_utf16_surrogate(static_cast<char16_t>(0xD7FFu)));
	CX_TEST_CHECK(cx::is_utf16_high_surrogate(static_cast<char16_t>(0xD800u)));
	CX_TEST_CHECK(cx::is_utf16_high_surrogate(static_cast<char16_t>(0xDBFFu)));
	CX_TEST_CHECK(!cx::is_utf16_high_surrogate(static_cast<char16_t>(0xDC00u)));
	CX_TEST_CHECK(cx::is_utf16_low_surrogate(static_cast<char16_t>(0xDC00u)));
	CX_TEST_CHECK(cx::is_utf16_low_surrogate(static_cast<char16_t>(0xDFFFu)));
	CX_TEST_CHECK(!cx::is_utf16_low_surrogate(static_cast<char16_t>(0xDBFFu)));
	CX_TEST_CHECK(!cx::is_utf16_surrogate(static_cast<char16_t>(0xE000u)));

	return true;
}

bool test_decode_scalar_primitive()
{
	char32_t scalar = 0;
	std::size_t consumed = 99;

	CX_TEST_CHECK(
		cx::decode_utf16_scalar(nullptr, 1, scalar, consumed) == CX_UTF16_INVALID_ARGUMENT);
	CX_TEST_CHECK(consumed == 0);

	CX_TEST_CHECK(
		cx::decode_utf16_scalar(nullptr, 0, scalar, consumed) == CX_UTF16_INCOMPLETE_SEQUENCE);
	CX_TEST_CHECK(consumed == 0);

	const char16_t bmp_units[] = {
		static_cast<char16_t>(0x0000u),
		static_cast<char16_t>(0xD7FFu),
		static_cast<char16_t>(0xE000u),
		static_cast<char16_t>(0xFFFFu)
	};
	for (char16_t unit : bmp_units)
	{
		CX_TEST_CHECK(cx::decode_utf16_scalar(&unit, 1, scalar, consumed) == CX_UTF16_OK);
		CX_TEST_CHECK(consumed == 1);
		CX_TEST_CHECK(scalar == static_cast<char32_t>(unit));
	}

	// Valid surrogate pair boundaries.
	const char16_t min_pair[] = {static_cast<char16_t>(0xD800u), static_cast<char16_t>(0xDC00u)};
	CX_TEST_CHECK(cx::decode_utf16_scalar(min_pair, 2, scalar, consumed) == CX_UTF16_OK);
	CX_TEST_CHECK(consumed == 2);
	CX_TEST_CHECK(scalar == static_cast<char32_t>(0x10000u));

	const char16_t max_pair[] = {static_cast<char16_t>(0xDBFFu), static_cast<char16_t>(0xDFFFu)};
	CX_TEST_CHECK(cx::decode_utf16_scalar(max_pair, 2, scalar, consumed) == CX_UTF16_OK);
	CX_TEST_CHECK(consumed == 2);
	CX_TEST_CHECK(scalar == static_cast<char32_t>(0x10FFFFu));

	// Truncated high surrogate.
	CX_TEST_CHECK(
		cx::decode_utf16_scalar(min_pair, 1, scalar, consumed) == CX_UTF16_INCOMPLETE_SEQUENCE);
	CX_TEST_CHECK(consumed == 0);

	// High surrogate followed by non-low surrogate.
	const char16_t bad_follow_bmp[] = {static_cast<char16_t>(0xD800u), static_cast<char16_t>(0x0041u)};
	CX_TEST_CHECK(
		cx::decode_utf16_scalar(bad_follow_bmp, 2, scalar, consumed) == CX_UTF16_INVALID_SEQUENCE);
	CX_TEST_CHECK(consumed == 1);

	const char16_t bad_follow_high[] = {static_cast<char16_t>(0xD800u), static_cast<char16_t>(0xDBFFu)};
	CX_TEST_CHECK(
		cx::decode_utf16_scalar(bad_follow_high, 2, scalar, consumed) == CX_UTF16_INVALID_SEQUENCE);
	CX_TEST_CHECK(consumed == 1);

	// Lone low surrogate.
	const char16_t lone_low = static_cast<char16_t>(0xDC00u);
	CX_TEST_CHECK(
		cx::decode_utf16_scalar(&lone_low, 1, scalar, consumed) == CX_UTF16_INVALID_SEQUENCE);
	CX_TEST_CHECK(consumed == 0);

	return true;
}

bool test_encode_scalar_primitive()
{
	char16_t dst[2] = {static_cast<char16_t>(0xBEEFu), static_cast<char16_t>(0xBEEFu)};
	std::size_t written = 99;

	CX_TEST_CHECK(
		cx::encode_utf16_scalar(U'A', nullptr, 1, written) == CX_UTF16_INVALID_ARGUMENT);
	CX_TEST_CHECK(written == 0);

	CX_TEST_CHECK(
		cx::encode_utf16_scalar(static_cast<char32_t>(0xD800u), dst, 0, written) ==
		CX_UTF16_INVALID_SEQUENCE);
	CX_TEST_CHECK(written == 0);

	CX_TEST_CHECK(
		cx::encode_utf16_scalar(static_cast<char32_t>(0x110000u), dst, 2, written) ==
		CX_UTF16_INVALID_SEQUENCE);
	CX_TEST_CHECK(written == 0);

	CX_TEST_CHECK(
		cx::encode_utf16_scalar(U'A', dst, 0, written) == CX_UTF16_OUTPUT_TOO_SMALL);
	CX_TEST_CHECK(written == 0);

	CX_TEST_CHECK(
		cx::encode_utf16_scalar(static_cast<char32_t>(0x10000u), dst, 1, written) ==
		CX_UTF16_OUTPUT_TOO_SMALL);
	CX_TEST_CHECK(written == 0);
	CX_TEST_CHECK(dst[0] == static_cast<char16_t>(0xBEEFu));

	CX_TEST_CHECK(
		cx::encode_utf16_scalar(static_cast<char32_t>(0xD7FFu), dst, 2, written) == CX_UTF16_OK);
	CX_TEST_CHECK(written == 1);
	CX_TEST_CHECK(dst[0] == static_cast<char16_t>(0xD7FFu));

	CX_TEST_CHECK(
		cx::encode_utf16_scalar(static_cast<char32_t>(0x10FFFFu), dst, 2, written) == CX_UTF16_OK);
	CX_TEST_CHECK(written == 2);
	CX_TEST_CHECK(dst[0] == static_cast<char16_t>(0xDBFFu));
	CX_TEST_CHECK(dst[1] == static_cast<char16_t>(0xDFFFu));

	return true;
}

bool test_streaming_decode_split_surrogate_and_boundaries()
{
	const char16_t input[] = {
		static_cast<char16_t>(0x0000u),
		static_cast<char16_t>(0xD800u),
		static_cast<char16_t>(0xDC00u),
		static_cast<char16_t>(0xD7FFu),
		static_cast<char16_t>(0xE000u),
		static_cast<char16_t>(0xD83Du),
		static_cast<char16_t>(0xDE00u),
		static_cast<char16_t>(0xDBFFu),
		static_cast<char16_t>(0xDFFFu),
		static_cast<char16_t>(0xFFFFu)
	};
	const char32_t expected[] = {
		static_cast<char32_t>(0x0000u),
		static_cast<char32_t>(0x10000u),
		static_cast<char32_t>(0xD7FFu),
		static_cast<char32_t>(0xE000u),
		static_cast<char32_t>(0x1F600u),
		static_cast<char32_t>(0x10FFFFu),
		static_cast<char32_t>(0xFFFFu)
	};

	cx::utf16_decode_state state{};
	char32_t decoded[7] = {};
	std::size_t out_pos = 0;

	// Feed one code unit at a time so every surrogate pair is split across calls.
	for (std::size_t i = 0; i < sizeof(input) / sizeof(input[0]); ++i)
	{
		std::size_t consumed = 0;
		std::size_t written = 0;
		const bool is_last = (i + 1 == sizeof(input) / sizeof(input[0]));
		CX_TEST_CHECK(
			cx::utf16_to_char32(state, &input[i], 1, decoded + out_pos, 1, consumed, written, is_last) ==
			CX_UTF16_OK);
		CX_TEST_CHECK(consumed == 1);
		out_pos += written;

		if (cx::is_utf16_high_surrogate(input[i]))
		{
			CX_TEST_CHECK(written == 0);
			CX_TEST_CHECK(cx::utf16_decode_pending(state) == 1);
			CX_TEST_CHECK(state.pending_high == input[i]);
		}
		else
		{
			CX_TEST_CHECK(written == 1);
			CX_TEST_CHECK(cx::utf16_decode_pending(state) == 0);
		}
	}

	CX_TEST_CHECK(out_pos == sizeof(expected) / sizeof(expected[0]));
	CX_TEST_CHECK(cx::utf16_decode_finish(state) == CX_UTF16_OK);
	for (std::size_t i = 0; i < out_pos; ++i)
		CX_TEST_CHECK(decoded[i] == expected[i]);

	return true;
}

bool test_streaming_decode_errors_and_output_too_small()
{
	// Pending high surrogate preserved across OUTPUT_TOO_SMALL.
	cx::utf16_decode_state state{};
	const char16_t hi = static_cast<char16_t>(0xD83Du);
	const char16_t lo = static_cast<char16_t>(0xDE00u);
	char32_t out = 0;
	std::size_t consumed = 0;
	std::size_t written = 0;

	CX_TEST_CHECK(cx::utf16_to_char32(state, &hi, 1, &out, 1, consumed, written, false) == CX_UTF16_OK);
	CX_TEST_CHECK(consumed == 1 && written == 0);
	CX_TEST_CHECK(cx::utf16_decode_pending(state) == 1);

	CX_TEST_CHECK(
		cx::utf16_to_char32(state, &lo, 1, &out, 0, consumed, written, true) ==
		CX_UTF16_OUTPUT_TOO_SMALL);
	CX_TEST_CHECK(consumed == 0 && written == 0);
	CX_TEST_CHECK(cx::utf16_decode_pending(state) == 1);
	CX_TEST_CHECK(state.pending_high == hi);

	CX_TEST_CHECK(cx::utf16_to_char32(state, &lo, 1, &out, 1, consumed, written, true) == CX_UTF16_OK);
	CX_TEST_CHECK(consumed == 1 && written == 1);
	CX_TEST_CHECK(out == static_cast<char32_t>(0x1F600u));
	CX_TEST_CHECK(cx::utf16_decode_pending(state) == 0);

	// Whole surrogate pair with zero output capacity rolls back cleanly.
	cx::utf16_decode_state_reset(state);
	const char16_t pair[] = {hi, lo};
	CX_TEST_CHECK(
		cx::utf16_to_char32(state, pair, 2, &out, 0, consumed, written, false) ==
		CX_UTF16_OUTPUT_TOO_SMALL);
	CX_TEST_CHECK(consumed == 0 && written == 0);
	CX_TEST_CHECK(cx::utf16_decode_pending(state) == 0);

	// Pending high surrogate at end_of_input fails while preserving state.
	CX_TEST_CHECK(
		cx::utf16_to_char32(state, &hi, 1, &out, 1, consumed, written, true) ==
		CX_UTF16_INVALID_SEQUENCE);
	CX_TEST_CHECK(consumed == 1 && written == 0);
	CX_TEST_CHECK(cx::utf16_decode_pending(state) == 1);
	CX_TEST_CHECK(cx::utf16_decode_finish(state) == CX_UTF16_INVALID_SEQUENCE);
	CX_TEST_CHECK(cx::utf16_decode_pending(state) == 1);

	// Pending high surrogate followed by non-low surrogate fails at index 0.
	const char16_t bmp = static_cast<char16_t>(0x0041u);
	CX_TEST_CHECK(
		cx::utf16_to_char32(state, &bmp, 1, &out, 1, consumed, written, false) ==
		CX_UTF16_INVALID_SEQUENCE);
	CX_TEST_CHECK(consumed == 0 && written == 0);
	CX_TEST_CHECK(cx::utf16_decode_pending(state) == 1);

	// Corrupted decode state is rejected.
	cx::utf16_decode_state bad_state{static_cast<char16_t>(0x0041u), 1};
	CX_TEST_CHECK(
		cx::utf16_to_char32(bad_state, &lo, 1, &out, 1, consumed, written, false) ==
		CX_UTF16_INVALID_ARGUMENT);

	return true;
}

bool test_streaming_encode_and_flush()
{
	const char32_t scalars[] = {
		static_cast<char32_t>(0x0000u),
		static_cast<char32_t>(0x10000u),
		static_cast<char32_t>(0xD7FFu),
		static_cast<char32_t>(0xE000u),
		static_cast<char32_t>(0x10FFFFu)
	};
	const char16_t expected_units[] = {
		static_cast<char16_t>(0x0000u),
		static_cast<char16_t>(0xD800u),
		static_cast<char16_t>(0xDC00u),
		static_cast<char16_t>(0xD7FFu),
		static_cast<char16_t>(0xE000u),
		static_cast<char16_t>(0xDBFFu),
		static_cast<char16_t>(0xDFFFu)
	};

	cx::utf16_encode_state state{};
	char16_t encoded[7] = {};
	std::size_t in_pos = 0;
	std::size_t out_pos = 0;

	while (in_pos < sizeof(scalars) / sizeof(scalars[0]) || cx::utf16_encode_pending(state) > 0)
	{
		std::size_t consumed = 0;
		std::size_t written = 0;
		const cx::utf16_status status = cx::char32_to_utf16(
			state,
			scalars + in_pos,
			(sizeof(scalars) / sizeof(scalars[0])) - in_pos,
			encoded + out_pos,
			1,
			consumed,
			written);
		CX_TEST_CHECK(status == CX_UTF16_OK || status == CX_UTF16_OUTPUT_TOO_SMALL);
		in_pos += consumed;
		out_pos += written;
		if (status == CX_UTF16_OK)
			break;
	}

	CX_TEST_CHECK(in_pos == sizeof(scalars) / sizeof(scalars[0]));
	CX_TEST_CHECK(out_pos == sizeof(expected_units) / sizeof(expected_units[0]));
	CX_TEST_CHECK(cx::utf16_encode_pending(state) == 0);
	for (std::size_t i = 0; i < out_pos; ++i)
		CX_TEST_CHECK(encoded[i] == expected_units[i]);

	// Explicit flush behavior across 0-cap and 1-cap buffers.
	const char32_t supp = static_cast<char32_t>(0x1F600u);
	char16_t unit = 0;
	std::size_t consumed = 0;
	std::size_t written = 0;
	CX_TEST_CHECK(
		cx::char32_to_utf16(state, &supp, 1, &unit, 1, consumed, written) ==
		CX_UTF16_OUTPUT_TOO_SMALL);
	CX_TEST_CHECK(consumed == 1 && written == 1);
	CX_TEST_CHECK(unit == static_cast<char16_t>(0xD83Du));
	CX_TEST_CHECK(cx::utf16_encode_pending(state) == 1);

	CX_TEST_CHECK(cx::utf16_encode_flush(state, &unit, 0, written) == CX_UTF16_OUTPUT_TOO_SMALL);
	CX_TEST_CHECK(written == 0 && cx::utf16_encode_pending(state) == 1);

	CX_TEST_CHECK(cx::utf16_encode_flush(state, &unit, 1, written) == CX_UTF16_OK);
	CX_TEST_CHECK(written == 1 && unit == static_cast<char16_t>(0xDE00u));
	CX_TEST_CHECK(cx::utf16_encode_pending(state) == 0);

	return true;
}

bool test_oneshot_and_measurement_helpers()
{
	const char32_t scalars[] = {
		static_cast<char32_t>(0x0041u),
		static_cast<char32_t>(0x10000u),
		static_cast<char32_t>(0xFFFFu),
		static_cast<char32_t>(0x10FFFFu)
	};
	std::size_t unit_count = 0;
	CX_TEST_CHECK(cx::char32_utf16_size(scalars, 4, unit_count) == CX_UTF16_OK);
	CX_TEST_CHECK(unit_count == 6);

	// One-shot encode never writes a partial high surrogate when buffer lacks room.
	char16_t small_dst[2] = {static_cast<char16_t>(0xBEEFu), static_cast<char16_t>(0xBEEFu)};
	std::size_t consumed = 0;
	std::size_t written = 0;
	CX_TEST_CHECK(
		cx::char32_to_utf16(scalars, 4, small_dst, 2, consumed, written) ==
		CX_UTF16_OUTPUT_TOO_SMALL);
	CX_TEST_CHECK(consumed == 1 && written == 1);
	CX_TEST_CHECK(small_dst[0] == static_cast<char16_t>(0x0041u));
	CX_TEST_CHECK(small_dst[1] == static_cast<char16_t>(0xBEEFu));

	char16_t full_dst[6] = {};
	CX_TEST_CHECK(cx::char32_to_utf16(scalars, 4, full_dst, 6, consumed, written) == CX_UTF16_OK);
	CX_TEST_CHECK(consumed == 4 && written == 6);

	std::size_t scalar_count = 0;
	CX_TEST_CHECK(cx::utf16_count_scalars(full_dst, 6, scalar_count) == CX_UTF16_OK);
	CX_TEST_CHECK(scalar_count == 4);

	char32_t roundtrip[4] = {};
	CX_TEST_CHECK(cx::utf16_to_char32(full_dst, 6, roundtrip, 4, consumed, written) == CX_UTF16_OK);
	CX_TEST_CHECK(consumed == 6 && written == 4);
	for (std::size_t i = 0; i < 4; ++i)
		CX_TEST_CHECK(roundtrip[i] == scalars[i]);

	const char16_t trailing_high[] = {static_cast<char16_t>(0x0041u), static_cast<char16_t>(0xD800u)};
	CX_TEST_CHECK(
		cx::utf16_count_scalars(trailing_high, 2, scalar_count) == CX_UTF16_INVALID_SEQUENCE);
	CX_TEST_CHECK(
		cx::utf16_to_char32(trailing_high, 2, roundtrip, 4, consumed, written) ==
		CX_UTF16_INVALID_SEQUENCE);
	CX_TEST_CHECK(written == 1 && roundtrip[0] == static_cast<char32_t>(0x0041u));

	return true;
}

#undef CX_TEST_CHECK

} // namespace

int main()
{
	if (!test_scalar_predicates_and_boundaries())
		return 1;
	if (!test_decode_scalar_primitive())
		return 1;
	if (!test_encode_scalar_primitive())
		return 1;
	if (!test_streaming_decode_split_surrogate_and_boundaries())
		return 1;
	if (!test_streaming_decode_errors_and_output_too_small())
		return 1;
	if (!test_streaming_encode_and_flush())
		return 1;
	if (!test_oneshot_and_measurement_helpers())
		return 1;
	return 0;
}
