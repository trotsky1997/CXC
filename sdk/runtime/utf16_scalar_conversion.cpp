// SPDX-License-Identifier: Apache-2.0
#include "cx/utf16_scalar_conversion.hpp"

namespace {

using usize = __SIZE_TYPE__;
using u8 = __UINT8_TYPE__;
using u16 = __UINT16_TYPE__;
using u32 = __UINT32_TYPE__;

constexpr bool is_valid_scalar_u32(u32 cp) noexcept
{
	return cp <= 0xD7FFu || (cp >= 0xE000u && cp <= 0x10FFFFu);
}

constexpr u8 encoded_units_u32(u32 cp) noexcept
{
	if (!is_valid_scalar_u32(cp))
		return 0;
	return cp <= 0xFFFFu ? 1 : 2;
}

constexpr bool is_high_surrogate_u16(u16 unit) noexcept
{
	return unit >= 0xD800u && unit <= 0xDBFFu;
}

constexpr bool is_low_surrogate_u16(u16 unit) noexcept
{
	return unit >= 0xDC00u && unit <= 0xDFFFu;
}

constexpr bool is_surrogate_u16(u16 unit) noexcept
{
	return unit >= 0xD800u && unit <= 0xDFFFu;
}

constexpr u32 assemble_surrogate_pair(u16 high, u16 low) noexcept
{
	return 0x10000u + ((static_cast<u32>(high - 0xD800u) << 10) | static_cast<u32>(low - 0xDC00u));
}

inline u8 encode_scalar_unchecked(u32 cp, u16* out) noexcept
{
	if (cp <= 0xFFFFu)
	{
		out[0] = static_cast<u16>(cp);
		return 1;
	}
	const u32 adjusted = cp - 0x10000u;
	out[0] = static_cast<u16>(0xD800u + (adjusted >> 10));
	out[1] = static_cast<u16>(0xDC00u + (adjusted & 0x3FFu));
	return 2;
}

inline bool validate_decode_state(const cx_utf16_decode_state* state) noexcept
{
	if (state->has_pending == 0)
		return true;
	if (state->has_pending != 1)
		return false;
	return is_high_surrogate_u16(static_cast<u16>(state->pending_high));
}

inline bool validate_encode_state(const cx_utf16_encode_state* state) noexcept
{
	return state->pending_len <= 2 && state->pending_offset <= state->pending_len;
}

inline void set_out(usize* ptr, usize value) noexcept
{
	if (ptr)
		*ptr = value;
}

} // namespace

extern "C" int cx_utf16_is_valid_scalar(cx_char32_t scalar) noexcept
{
	return is_valid_scalar_u32(static_cast<u32>(scalar)) ? 1 : 0;
}

extern "C" int cx_utf16_is_high_surrogate(cx_char16_t unit) noexcept
{
	return is_high_surrogate_u16(static_cast<u16>(unit)) ? 1 : 0;
}

extern "C" int cx_utf16_is_low_surrogate(cx_char16_t unit) noexcept
{
	return is_low_surrogate_u16(static_cast<u16>(unit)) ? 1 : 0;
}

extern "C" int cx_utf16_is_surrogate(cx_char16_t unit) noexcept
{
	return is_surrogate_u16(static_cast<u16>(unit)) ? 1 : 0;
}

extern "C" usize cx_utf16_encoded_size(cx_char32_t scalar) noexcept
{
	return static_cast<usize>(encoded_units_u32(static_cast<u32>(scalar)));
}

extern "C" void cx_utf16_decode_state_init(cx_utf16_decode_state* state) noexcept
{
	cx_utf16_decode_state_reset(state);
}

extern "C" void cx_utf16_decode_state_reset(cx_utf16_decode_state* state) noexcept
{
	if (!state)
		return;
	state->pending_high = 0;
	state->has_pending = 0;
}

extern "C" usize cx_utf16_decode_pending(const cx_utf16_decode_state* state) noexcept
{
	if (!state || !validate_decode_state(state))
		return 0;
	return static_cast<usize>(state->has_pending);
}

extern "C" void cx_utf16_encode_state_init(cx_utf16_encode_state* state) noexcept
{
	cx_utf16_encode_state_reset(state);
}

extern "C" void cx_utf16_encode_state_reset(cx_utf16_encode_state* state) noexcept
{
	if (!state)
		return;
	state->units[0] = 0;
	state->units[1] = 0;
	state->pending_offset = 0;
	state->pending_len = 0;
}

extern "C" usize cx_utf16_encode_pending(const cx_utf16_encode_state* state) noexcept
{
	if (!state || !validate_encode_state(state))
		return 0;
	return static_cast<usize>(state->pending_len - state->pending_offset);
}

extern "C" cx_utf16_status cx_utf16_decode_scalar(
	const cx_char16_t* src,
	usize src_len,
	cx_char32_t* out_scalar,
	usize* out_consumed) noexcept
{
	set_out(out_consumed, 0);
	if (!src && src_len > 0)
		return CX_UTF16_INVALID_ARGUMENT;
	if (src_len == 0)
		return CX_UTF16_INCOMPLETE_SEQUENCE;

	const u16 u0 = static_cast<u16>(src[0]);
	if (!is_surrogate_u16(u0))
	{
		if (out_scalar)
			*out_scalar = static_cast<cx_char32_t>(u0);
		set_out(out_consumed, 1);
		return CX_UTF16_OK;
	}
	if (is_low_surrogate_u16(u0))
		return CX_UTF16_INVALID_SEQUENCE;

	if (src_len < 2)
		return CX_UTF16_INCOMPLETE_SEQUENCE;

	const u16 u1 = static_cast<u16>(src[1]);
	if (!is_low_surrogate_u16(u1))
	{
		set_out(out_consumed, 1);
		return CX_UTF16_INVALID_SEQUENCE;
	}

	if (out_scalar)
		*out_scalar = static_cast<cx_char32_t>(assemble_surrogate_pair(u0, u1));
	set_out(out_consumed, 2);
	return CX_UTF16_OK;
}

extern "C" cx_utf16_status cx_utf16_encode_scalar(
	cx_char32_t scalar,
	cx_char16_t* dst,
	usize dst_cap,
	usize* out_written) noexcept
{
	set_out(out_written, 0);
	if (!dst && dst_cap > 0)
		return CX_UTF16_INVALID_ARGUMENT;

	const u32 cp = static_cast<u32>(scalar);
	const u8 len = encoded_units_u32(cp);
	if (len == 0)
		return CX_UTF16_INVALID_SEQUENCE;
	if (dst_cap < static_cast<usize>(len))
		return CX_UTF16_OUTPUT_TOO_SMALL;

	u16 tmp[2];
	encode_scalar_unchecked(cp, tmp);
	for (u8 i = 0; i < len; ++i)
		dst[i] = static_cast<cx_char16_t>(tmp[i]);
	set_out(out_written, static_cast<usize>(len));
	return CX_UTF16_OK;
}

extern "C" cx_utf16_status cx_utf16_to_char32_stream(
	cx_utf16_decode_state* state,
	const cx_char16_t* src,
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
		return CX_UTF16_INVALID_ARGUMENT;
	if (!validate_decode_state(state))
		return CX_UTF16_INVALID_ARGUMENT;

	usize consumed = 0;
	usize written = 0;
	usize checkpoint_consumed = 0;
	cx_char16_t checkpoint_high = state->pending_high;
	u8 checkpoint_has_pending = state->has_pending;

	while (consumed < src_len)
	{
		const u16 unit = static_cast<u16>(src[consumed]);

		if (state->has_pending != 0)
		{
			if (!is_low_surrogate_u16(unit))
			{
				set_out(out_consumed, consumed);
				set_out(out_written, written);
				return CX_UTF16_INVALID_SEQUENCE;
			}
			if (written == dst_cap)
			{
				consumed = checkpoint_consumed;
				state->pending_high = checkpoint_high;
				state->has_pending = checkpoint_has_pending;
				set_out(out_consumed, consumed);
				set_out(out_written, written);
				return CX_UTF16_OUTPUT_TOO_SMALL;
			}
			dst[written++] = static_cast<cx_char32_t>(
				assemble_surrogate_pair(static_cast<u16>(state->pending_high), unit));
			state->pending_high = 0;
			state->has_pending = 0;
			++consumed;
			checkpoint_consumed = consumed;
			checkpoint_high = 0;
			checkpoint_has_pending = 0;
			continue;
		}

		if (!is_surrogate_u16(unit))
		{
			if (written == dst_cap)
			{
				set_out(out_consumed, consumed);
				set_out(out_written, written);
				return CX_UTF16_OUTPUT_TOO_SMALL;
			}
			dst[written++] = static_cast<cx_char32_t>(unit);
			++consumed;
			checkpoint_consumed = consumed;
			checkpoint_high = 0;
			checkpoint_has_pending = 0;
			continue;
		}

		if (is_high_surrogate_u16(unit))
		{
			state->pending_high = static_cast<cx_char16_t>(unit);
			state->has_pending = 1;
			++consumed;
			continue;
		}

		set_out(out_consumed, consumed);
		set_out(out_written, written);
		return CX_UTF16_INVALID_SEQUENCE;
	}

	set_out(out_consumed, consumed);
	set_out(out_written, written);
	if (end_of_input != 0 && state->has_pending != 0)
		return CX_UTF16_INVALID_SEQUENCE;
	return CX_UTF16_OK;
}

extern "C" cx_utf16_status cx_utf16_decode_finish(cx_utf16_decode_state* state) noexcept
{
	if (!state || !validate_decode_state(state))
		return CX_UTF16_INVALID_ARGUMENT;
	if (state->has_pending != 0)
		return CX_UTF16_INVALID_SEQUENCE;
	return CX_UTF16_OK;
}

extern "C" cx_utf16_status cx_utf16_to_char32(
	const cx_char16_t* src,
	usize src_len,
	cx_char32_t* dst,
	usize dst_cap,
	usize* out_consumed,
	usize* out_written) noexcept
{
	cx_utf16_decode_state state = {0, 0};
	return cx_utf16_to_char32_stream(
		&state,
		src,
		src_len,
		dst,
		dst_cap,
		out_consumed,
		out_written,
		1);
}

extern "C" cx_utf16_status cx_char32_to_utf16_stream(
	cx_utf16_encode_state* state,
	const cx_char32_t* src,
	usize src_len,
	cx_char16_t* dst,
	usize dst_cap,
	usize* out_consumed,
	usize* out_written) noexcept
{
	set_out(out_consumed, 0);
	set_out(out_written, 0);

	if (!state || (!src && src_len > 0) || (!dst && dst_cap > 0))
		return CX_UTF16_INVALID_ARGUMENT;
	if (!validate_encode_state(state))
		return CX_UTF16_INVALID_ARGUMENT;

	usize written = 0;
	while (state->pending_offset < state->pending_len)
	{
		if (written == dst_cap)
		{
			set_out(out_written, written);
			return CX_UTF16_OUTPUT_TOO_SMALL;
		}
		dst[written++] = state->units[state->pending_offset++];
	}
	if (state->pending_len != 0)
		cx_utf16_encode_state_reset(state);

	usize consumed = 0;
	while (consumed < src_len)
	{
		const u32 cp = static_cast<u32>(src[consumed]);
		const u8 len = encoded_units_u32(cp);
		if (len == 0)
		{
			set_out(out_consumed, consumed);
			set_out(out_written, written);
			return CX_UTF16_INVALID_SEQUENCE;
		}
		if (written == dst_cap)
		{
			set_out(out_consumed, consumed);
			set_out(out_written, written);
			return CX_UTF16_OUTPUT_TOO_SMALL;
		}

		u16 tmp[2];
		encode_scalar_unchecked(cp, tmp);
		++consumed;
		if (dst_cap - written >= static_cast<usize>(len))
		{
			for (u8 i = 0; i < len; ++i)
				dst[written++] = static_cast<cx_char16_t>(tmp[i]);
		}
		else
		{
			dst[written++] = static_cast<cx_char16_t>(tmp[0]);
			state->units[0] = static_cast<cx_char16_t>(tmp[0]);
			state->units[1] = static_cast<cx_char16_t>(tmp[1]);
			state->pending_offset = 1;
			state->pending_len = 2;
			set_out(out_consumed, consumed);
			set_out(out_written, written);
			return CX_UTF16_OUTPUT_TOO_SMALL;
		}
	}

	set_out(out_consumed, consumed);
	set_out(out_written, written);
	return CX_UTF16_OK;
}

extern "C" cx_utf16_status cx_utf16_encode_flush(
	cx_utf16_encode_state* state,
	cx_char16_t* dst,
	usize dst_cap,
	usize* out_written) noexcept
{
	set_out(out_written, 0);
	if (!state || (!dst && dst_cap > 0))
		return CX_UTF16_INVALID_ARGUMENT;
	if (!validate_encode_state(state))
		return CX_UTF16_INVALID_ARGUMENT;

	usize written = 0;
	while (state->pending_offset < state->pending_len)
	{
		if (written == dst_cap)
		{
			set_out(out_written, written);
			return CX_UTF16_OUTPUT_TOO_SMALL;
		}
		dst[written++] = state->units[state->pending_offset++];
	}
	cx_utf16_encode_state_reset(state);
	set_out(out_written, written);
	return CX_UTF16_OK;
}

extern "C" cx_utf16_status cx_char32_to_utf16(
	const cx_char32_t* src,
	usize src_len,
	cx_char16_t* dst,
	usize dst_cap,
	usize* out_consumed,
	usize* out_written) noexcept
{
	set_out(out_consumed, 0);
	set_out(out_written, 0);
	if ((!src && src_len > 0) || (!dst && dst_cap > 0))
		return CX_UTF16_INVALID_ARGUMENT;

	usize consumed = 0;
	usize written = 0;
	while (consumed < src_len)
	{
		const u32 cp = static_cast<u32>(src[consumed]);
		const u8 len = encoded_units_u32(cp);
		if (len == 0)
		{
			set_out(out_consumed, consumed);
			set_out(out_written, written);
			return CX_UTF16_INVALID_SEQUENCE;
		}
		if (dst_cap - written < static_cast<usize>(len))
		{
			set_out(out_consumed, consumed);
			set_out(out_written, written);
			return CX_UTF16_OUTPUT_TOO_SMALL;
		}

		u16 tmp[2];
		encode_scalar_unchecked(cp, tmp);
		for (u8 i = 0; i < len; ++i)
			dst[written++] = static_cast<cx_char16_t>(tmp[i]);
		++consumed;
	}

	set_out(out_consumed, consumed);
	set_out(out_written, written);
	return CX_UTF16_OK;
}

extern "C" cx_utf16_status cx_utf16_count_scalars(
	const cx_char16_t* src,
	usize src_len,
	usize* out_count) noexcept
{
	set_out(out_count, 0);
	if (!src && src_len > 0)
		return CX_UTF16_INVALID_ARGUMENT;

	usize i = 0;
	usize count = 0;
	while (i < src_len)
	{
		const u16 u0 = static_cast<u16>(src[i]);
		if (!is_surrogate_u16(u0))
		{
			++count;
			++i;
			continue;
		}
		if (is_high_surrogate_u16(u0))
		{
			if (i + 1 >= src_len || !is_low_surrogate_u16(static_cast<u16>(src[i + 1])))
				return CX_UTF16_INVALID_SEQUENCE;
			++count;
			i += 2;
			continue;
		}
		return CX_UTF16_INVALID_SEQUENCE;
	}

	set_out(out_count, count);
	return CX_UTF16_OK;
}

extern "C" cx_utf16_status cx_char32_utf16_size(
	const cx_char32_t* src,
	usize src_len,
	usize* out_units) noexcept
{
	set_out(out_units, 0);
	if (!src && src_len > 0)
		return CX_UTF16_INVALID_ARGUMENT;

	constexpr usize max_usize = static_cast<usize>(-1);
	usize total = 0;
	for (usize i = 0; i < src_len; ++i)
	{
		const u8 len = encoded_units_u32(static_cast<u32>(src[i]));
		if (len == 0)
			return CX_UTF16_INVALID_SEQUENCE;
		if (total > max_usize - static_cast<usize>(len))
			return CX_UTF16_INVALID_ARGUMENT;
		total += static_cast<usize>(len);
	}

	set_out(out_units, total);
	return CX_UTF16_OK;
}
