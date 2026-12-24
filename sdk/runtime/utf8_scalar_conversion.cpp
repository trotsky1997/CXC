// SPDX-License-Identifier: Apache-2.0
#include "cx/utf8_scalar_conversion.hpp"

namespace {

using usize = __SIZE_TYPE__;
using u8 = __UINT8_TYPE__;
using u32 = __UINT32_TYPE__;

constexpr bool is_valid_scalar_u32(u32 cp) noexcept
{
	return cp <= 0xD7FFu || (cp >= 0xE000u && cp <= 0x10FFFFu);
}

constexpr u8 encoded_size_u32(u32 cp) noexcept
{
	if (!is_valid_scalar_u32(cp))
		return 0;
	if (cp <= 0x7Fu)
		return 1;
	if (cp <= 0x7FFu)
		return 2;
	if (cp <= 0xFFFFu)
		return 3;
	return 4;
}

constexpr u8 lead_sequence_length(u8 b0) noexcept
{
	if (b0 <= 0x7Fu)
		return 1;
	if (b0 >= 0xC2u && b0 <= 0xDFu)
		return 2;
	if (b0 >= 0xE0u && b0 <= 0xEFu)
		return 3;
	if (b0 >= 0xF0u && b0 <= 0xF4u)
		return 4;
	return 0;
}

constexpr bool is_valid_continuation_at(u8 b0, u8 expected_len, u8 index, u8 byte) noexcept
{
	if (index == 1)
	{
		if (expected_len == 3 && b0 == 0xE0u)
			return byte >= 0xA0u && byte <= 0xBFu;
		if (expected_len == 3 && b0 == 0xEDu)
			return byte >= 0x80u && byte <= 0x9Fu;
		if (expected_len == 4 && b0 == 0xF0u)
			return byte >= 0x90u && byte <= 0xBFu;
		if (expected_len == 4 && b0 == 0xF4u)
			return byte >= 0x80u && byte <= 0x8Fu;
	}
	return byte >= 0x80u && byte <= 0xBFu;
}

constexpr u32 assemble_scalar(const u8* bytes, u8 expected_len) noexcept
{
	switch (expected_len)
	{
	case 1:
		return static_cast<u32>(bytes[0]);
	case 2:
		return (static_cast<u32>(bytes[0] & 0x1Fu) << 6) | static_cast<u32>(bytes[1] & 0x3Fu);
	case 3:
		return (static_cast<u32>(bytes[0] & 0x0Fu) << 12) | (static_cast<u32>(bytes[1] & 0x3Fu) << 6) |
			static_cast<u32>(bytes[2] & 0x3Fu);
	case 4:
		return (static_cast<u32>(bytes[0] & 0x07u) << 18) | (static_cast<u32>(bytes[1] & 0x3Fu) << 12) |
			(static_cast<u32>(bytes[2] & 0x3Fu) << 6) | static_cast<u32>(bytes[3] & 0x3Fu);
	default:
		return 0;
	}
}

inline u8 encode_scalar_unchecked(u32 cp, u8* out) noexcept
{
	if (cp <= 0x7Fu)
	{
		out[0] = static_cast<u8>(cp);
		return 1;
	}
	if (cp <= 0x7FFu)
	{
		out[0] = static_cast<u8>(0xC0u | (cp >> 6));
		out[1] = static_cast<u8>(0x80u | (cp & 0x3Fu));
		return 2;
	}
	if (cp <= 0xFFFFu)
	{
		out[0] = static_cast<u8>(0xE0u | (cp >> 12));
		out[1] = static_cast<u8>(0x80u | ((cp >> 6) & 0x3Fu));
		out[2] = static_cast<u8>(0x80u | (cp & 0x3Fu));
		return 3;
	}
	out[0] = static_cast<u8>(0xF0u | (cp >> 18));
	out[1] = static_cast<u8>(0x80u | ((cp >> 12) & 0x3Fu));
	out[2] = static_cast<u8>(0x80u | ((cp >> 6) & 0x3Fu));
	out[3] = static_cast<u8>(0x80u | (cp & 0x3Fu));
	return 4;
}

inline bool validate_decode_state(const cx_utf8_decode_state* state) noexcept
{
	if (state->pending_len == 0)
		return true;
	if (state->expected_len < 2 || state->expected_len > 4 || state->pending_len >= state->expected_len)
		return false;
	if (lead_sequence_length(state->bytes[0]) != state->expected_len)
		return false;
	for (u8 i = 1; i < state->pending_len; ++i)
	{
		if (!is_valid_continuation_at(state->bytes[0], state->expected_len, i, state->bytes[i]))
			return false;
	}
	return true;
}

inline bool validate_encode_state(const cx_utf8_encode_state* state) noexcept
{
	return state->pending_len <= 4 && state->pending_offset <= state->pending_len;
}

inline void set_out(usize* ptr, usize value) noexcept
{
	if (ptr)
		*ptr = value;
}

} // namespace

extern "C" int cx_utf8_is_valid_scalar(cx_char32_t scalar) noexcept
{
	return is_valid_scalar_u32(static_cast<u32>(scalar)) ? 1 : 0;
}

extern "C" usize cx_utf8_encoded_size(cx_char32_t scalar) noexcept
{
	return static_cast<usize>(encoded_size_u32(static_cast<u32>(scalar)));
}

extern "C" void cx_utf8_decode_state_init(cx_utf8_decode_state* state) noexcept
{
	cx_utf8_decode_state_reset(state);
}

extern "C" void cx_utf8_decode_state_reset(cx_utf8_decode_state* state) noexcept
{
	if (!state)
		return;
	for (u8& b : state->bytes)
		b = 0;
	state->pending_len = 0;
	state->expected_len = 0;
}

extern "C" usize cx_utf8_decode_pending(const cx_utf8_decode_state* state) noexcept
{
	if (!state || !validate_decode_state(state))
		return 0;
	return static_cast<usize>(state->pending_len);
}

extern "C" void cx_utf8_encode_state_init(cx_utf8_encode_state* state) noexcept
{
	cx_utf8_encode_state_reset(state);
}

extern "C" void cx_utf8_encode_state_reset(cx_utf8_encode_state* state) noexcept
{
	if (!state)
		return;
	for (u8& b : state->bytes)
		b = 0;
	state->pending_offset = 0;
	state->pending_len = 0;
}

extern "C" usize cx_utf8_encode_pending(const cx_utf8_encode_state* state) noexcept
{
	if (!state || !validate_encode_state(state))
		return 0;
	return static_cast<usize>(state->pending_len - state->pending_offset);
}

extern "C" cx_utf8_status cx_utf8_decode_scalar(
	const char* src,
	usize src_len,
	cx_char32_t* out_scalar,
	usize* out_consumed) noexcept
{
	set_out(out_consumed, 0);
	if (!src && src_len > 0)
		return CX_UTF8_INVALID_ARGUMENT;
	if (src_len == 0)
		return CX_UTF8_INCOMPLETE_SEQUENCE;

	const u8 b0 = static_cast<u8>(src[0]);
	const u8 expected_len = lead_sequence_length(b0);
	if (expected_len == 0)
		return CX_UTF8_INVALID_SEQUENCE;

	u8 bytes[4] = {b0, 0, 0, 0};
	const usize check_len = src_len < expected_len ? src_len : static_cast<usize>(expected_len);
	for (usize i = 1; i < check_len; ++i)
	{
		const u8 bi = static_cast<u8>(src[i]);
		if (!is_valid_continuation_at(b0, expected_len, static_cast<u8>(i), bi))
		{
			set_out(out_consumed, i);
			return CX_UTF8_INVALID_SEQUENCE;
		}
		bytes[i] = bi;
	}

	if (src_len < expected_len)
		return CX_UTF8_INCOMPLETE_SEQUENCE;

	if (out_scalar)
		*out_scalar = static_cast<cx_char32_t>(assemble_scalar(bytes, expected_len));
	set_out(out_consumed, static_cast<usize>(expected_len));
	return CX_UTF8_OK;
}

extern "C" cx_utf8_status cx_utf8_encode_scalar(
	cx_char32_t scalar,
	char* dst,
	usize dst_cap,
	usize* out_written) noexcept
{
	set_out(out_written, 0);
	if (!dst && dst_cap > 0)
		return CX_UTF8_INVALID_ARGUMENT;

	const u32 cp = static_cast<u32>(scalar);
	const u8 len = encoded_size_u32(cp);
	if (len == 0)
		return CX_UTF8_INVALID_SEQUENCE;
	if (dst_cap < static_cast<usize>(len))
		return CX_UTF8_OUTPUT_TOO_SMALL;

	u8 tmp[4];
	encode_scalar_unchecked(cp, tmp);
	for (u8 i = 0; i < len; ++i)
		dst[i] = static_cast<char>(tmp[i]);
	set_out(out_written, static_cast<usize>(len));
	return CX_UTF8_OK;
}

extern "C" cx_utf8_status cx_utf8_to_char32_stream(
	cx_utf8_decode_state* state,
	const char* src,
	usize src_len,
	cx_char32_t* dst,
	usize dst_cap,
	usize* out_consumed,
	usize* out_written,
	int end_of_input) noexcept
{
	set_out(out_consumed, 0);
	set_out(out_written, 0);

	if (!state || (!src && src_len > 0) || (!dst && dst_cap > 0))
		return CX_UTF8_INVALID_ARGUMENT;
	if (!validate_decode_state(state))
		return CX_UTF8_INVALID_ARGUMENT;

	usize consumed = 0;
	usize written = 0;
	usize checkpoint_consumed = 0;
	u8 checkpoint_pending = state->pending_len;
	u8 checkpoint_expected = state->pending_len == 0 ? 0 : state->expected_len;

	while (consumed < src_len)
	{
		const u8 byte = static_cast<u8>(src[consumed]);

		if (state->pending_len == 0)
		{
			checkpoint_consumed = consumed;
			checkpoint_pending = 0;
			checkpoint_expected = 0;

			const u8 expected_len = lead_sequence_length(byte);
			if (expected_len == 0)
			{
				set_out(out_consumed, consumed);
				set_out(out_written, written);
				return CX_UTF8_INVALID_SEQUENCE;
			}
			if (expected_len == 1)
			{
				if (written == dst_cap)
				{
					set_out(out_consumed, consumed);
					set_out(out_written, written);
					return CX_UTF8_OUTPUT_TOO_SMALL;
				}
				dst[written++] = static_cast<cx_char32_t>(byte);
				++consumed;
				checkpoint_consumed = consumed;
				continue;
			}

			state->bytes[0] = byte;
			state->pending_len = 1;
			state->expected_len = expected_len;
			++consumed;
			continue;
		}

		if (!is_valid_continuation_at(state->bytes[0], state->expected_len, state->pending_len, byte))
		{
			set_out(out_consumed, consumed);
			set_out(out_written, written);
			return CX_UTF8_INVALID_SEQUENCE;
		}

		if (state->pending_len + 1 < state->expected_len)
		{
			state->bytes[state->pending_len++] = byte;
			++consumed;
			continue;
		}

		// Completing byte reached; emit only if output capacity permits.
		// Otherwise roll back this call's contribution to the current scalar
		// while preserving any prior chunk's partial bytes in state.
		if (written == dst_cap)
		{
			state->pending_len = checkpoint_pending;
			state->expected_len = checkpoint_expected;
			set_out(out_consumed, checkpoint_consumed);
			set_out(out_written, written);
			return CX_UTF8_OUTPUT_TOO_SMALL;
		}

		state->bytes[state->pending_len++] = byte;
		dst[written++] = static_cast<cx_char32_t>(assemble_scalar(state->bytes, state->expected_len));
		state->pending_len = 0;
		state->expected_len = 0;
		++consumed;
		checkpoint_consumed = consumed;
		checkpoint_pending = 0;
		checkpoint_expected = 0;
	}

	set_out(out_consumed, consumed);
	set_out(out_written, written);

	if (end_of_input && state->pending_len != 0)
		return CX_UTF8_INVALID_SEQUENCE;

	return CX_UTF8_OK;
}

extern "C" cx_utf8_status cx_utf8_decode_finish(cx_utf8_decode_state* state) noexcept
{
	if (!state || !validate_decode_state(state))
		return CX_UTF8_INVALID_ARGUMENT;
	if (state->pending_len != 0)
		return CX_UTF8_INVALID_SEQUENCE;
	return CX_UTF8_OK;
}

extern "C" cx_utf8_status cx_utf8_to_char32(
	const char* src,
	usize src_len,
	cx_char32_t* dst,
	usize dst_cap,
	usize* out_consumed,
	usize* out_written) noexcept
{
	cx_utf8_decode_state state{};
	return cx_utf8_to_char32_stream(&state, src, src_len, dst, dst_cap, out_consumed, out_written, 1);
}

extern "C" cx_utf8_status cx_char32_to_utf8_stream(
	cx_utf8_encode_state* state,
	const cx_char32_t* src,
	usize src_len,
	char* dst,
	usize dst_cap,
	usize* out_consumed,
	usize* out_written) noexcept
{
	set_out(out_consumed, 0);
	set_out(out_written, 0);

	if (!state || (!src && src_len > 0) || (!dst && dst_cap > 0))
		return CX_UTF8_INVALID_ARGUMENT;
	if (!validate_encode_state(state))
		return CX_UTF8_INVALID_ARGUMENT;

	usize consumed = 0;
	usize written = 0;

	if (state->pending_offset < state->pending_len)
	{
		while (state->pending_offset < state->pending_len && written < dst_cap)
			dst[written++] = static_cast<char>(state->bytes[state->pending_offset++]);

		if (state->pending_offset < state->pending_len)
		{
			set_out(out_written, written);
			return CX_UTF8_OUTPUT_TOO_SMALL;
		}
		state->pending_offset = 0;
		state->pending_len = 0;
	}

	while (consumed < src_len)
	{
		const u32 cp = static_cast<u32>(src[consumed]);
		const u8 len = encoded_size_u32(cp);
		if (len == 0)
		{
			set_out(out_consumed, consumed);
			set_out(out_written, written);
			return CX_UTF8_INVALID_SEQUENCE;
		}

		u8 tmp[4];
		encode_scalar_unchecked(cp, tmp);

		const usize avail = dst_cap - written;
		if (avail >= static_cast<usize>(len))
		{
			for (u8 i = 0; i < len; ++i)
				dst[written + i] = static_cast<char>(tmp[i]);
			written += static_cast<usize>(len);
			++consumed;
			continue;
		}

		if (avail == 0)
		{
			set_out(out_consumed, consumed);
			set_out(out_written, written);
			return CX_UTF8_OUTPUT_TOO_SMALL;
		}

		for (usize i = 0; i < avail; ++i)
			dst[written + i] = static_cast<char>(tmp[i]);
		for (u8 i = 0; i < len; ++i)
			state->bytes[i] = tmp[i];
		state->pending_offset = static_cast<u8>(avail);
		state->pending_len = len;
		written += avail;
		++consumed;
		set_out(out_consumed, consumed);
		set_out(out_written, written);
		return CX_UTF8_OUTPUT_TOO_SMALL;
	}

	set_out(out_consumed, consumed);
	set_out(out_written, written);
	return CX_UTF8_OK;
}

extern "C" cx_utf8_status cx_utf8_encode_flush(
	cx_utf8_encode_state* state,
	char* dst,
	usize dst_cap,
	usize* out_written) noexcept
{
	set_out(out_written, 0);
	if (!state || (!dst && dst_cap > 0) || !validate_encode_state(state))
		return CX_UTF8_INVALID_ARGUMENT;

	usize written = 0;
	while (state->pending_offset < state->pending_len && written < dst_cap)
		dst[written++] = static_cast<char>(state->bytes[state->pending_offset++]);

	set_out(out_written, written);
	if (state->pending_offset < state->pending_len)
		return CX_UTF8_OUTPUT_TOO_SMALL;

	state->pending_offset = 0;
	state->pending_len = 0;
	return CX_UTF8_OK;
}

extern "C" cx_utf8_status cx_char32_to_utf8(
	const cx_char32_t* src,
	usize src_len,
	char* dst,
	usize dst_cap,
	usize* out_consumed,
	usize* out_written) noexcept
{
	set_out(out_consumed, 0);
	set_out(out_written, 0);

	if ((!src && src_len > 0) || (!dst && dst_cap > 0))
		return CX_UTF8_INVALID_ARGUMENT;

	usize consumed = 0;
	usize written = 0;

	while (consumed < src_len)
	{
		const u32 cp = static_cast<u32>(src[consumed]);
		const u8 len = encoded_size_u32(cp);
		if (len == 0)
		{
			set_out(out_consumed, consumed);
			set_out(out_written, written);
			return CX_UTF8_INVALID_SEQUENCE;
		}
		if (dst_cap - written < static_cast<usize>(len))
		{
			set_out(out_consumed, consumed);
			set_out(out_written, written);
			return CX_UTF8_OUTPUT_TOO_SMALL;
		}

		u8 tmp[4];
		encode_scalar_unchecked(cp, tmp);
		for (u8 i = 0; i < len; ++i)
			dst[written + i] = static_cast<char>(tmp[i]);
		written += static_cast<usize>(len);
		++consumed;
	}

	set_out(out_consumed, consumed);
	set_out(out_written, written);
	return CX_UTF8_OK;
}

extern "C" cx_utf8_status cx_utf8_count_scalars(
	const char* src,
	usize src_len,
	usize* out_count) noexcept
{
	if ((!src && src_len > 0) || !out_count)
		return CX_UTF8_INVALID_ARGUMENT;

	*out_count = 0;
	usize offset = 0;
	usize count = 0;

	while (offset < src_len)
	{
		usize step = 0;
		cx_char32_t scalar = 0;
		const cx_utf8_status st = cx_utf8_decode_scalar(src + offset, src_len - offset, &scalar, &step);
		if (st != CX_UTF8_OK)
			return CX_UTF8_INVALID_SEQUENCE;
		offset += step;
		++count;
	}

	*out_count = count;
	return CX_UTF8_OK;
}

extern "C" cx_utf8_status cx_char32_utf8_size(
	const cx_char32_t* src,
	usize src_len,
	usize* out_bytes) noexcept
{
	if ((!src && src_len > 0) || !out_bytes)
		return CX_UTF8_INVALID_ARGUMENT;

	*out_bytes = 0;
	usize total = 0;

	for (usize i = 0; i < src_len; ++i)
	{
		const u8 len = encoded_size_u32(static_cast<u32>(src[i]));
		if (len == 0)
			return CX_UTF8_INVALID_SEQUENCE;
		if (total > static_cast<usize>(-1) - static_cast<usize>(len))
			return CX_UTF8_OUTPUT_TOO_SMALL;
		total += static_cast<usize>(len);
	}

	*out_bytes = total;
	return CX_UTF8_OK;
}
