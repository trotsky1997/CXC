// SPDX-License-Identifier: Apache-2.0
#pragma once

// Independent, allocation-free, bounded UTF-16 <-> Unicode scalar (char32_t)
// conversion primitives and streaming state for the freestanding CX runtime.

#ifdef __cplusplus
extern "C" {
#define CX_UTF16_NOEXCEPT noexcept
using cx_char16_t = char16_t;
using cx_char32_t = char32_t;
#else
#define CX_UTF16_NOEXCEPT
typedef __UINT16_TYPE__ cx_char16_t;
typedef __UINT32_TYPE__ cx_char32_t;
#endif

typedef enum cx_utf16_status
{
	CX_UTF16_OK = 0,
	CX_UTF16_INVALID_SEQUENCE = 1,
	CX_UTF16_OUTPUT_TOO_SMALL = 2,
	CX_UTF16_INCOMPLETE_SEQUENCE = 3,
	CX_UTF16_INVALID_ARGUMENT = 4
} cx_utf16_status;

// Streaming decoder state for UTF-16 -> char32_t split across input chunks.
// Zero-initialization represents an empty state.
typedef struct cx_utf16_decode_state
{
	cx_char16_t pending_high;
	__UINT8_TYPE__ has_pending;
} cx_utf16_decode_state;

// Streaming encoder state for char32_t -> UTF-16 split across small output buffers.
// Zero-initialization represents an empty state.
typedef struct cx_utf16_encode_state
{
	cx_char16_t units[2];
	__UINT8_TYPE__ pending_offset;
	__UINT8_TYPE__ pending_len;
} cx_utf16_encode_state;

int cx_utf16_is_valid_scalar(cx_char32_t scalar) CX_UTF16_NOEXCEPT;
int cx_utf16_is_high_surrogate(cx_char16_t unit) CX_UTF16_NOEXCEPT;
int cx_utf16_is_low_surrogate(cx_char16_t unit) CX_UTF16_NOEXCEPT;
int cx_utf16_is_surrogate(cx_char16_t unit) CX_UTF16_NOEXCEPT;
__SIZE_TYPE__ cx_utf16_encoded_size(cx_char32_t scalar) CX_UTF16_NOEXCEPT;

void cx_utf16_decode_state_init(cx_utf16_decode_state* state) CX_UTF16_NOEXCEPT;
void cx_utf16_decode_state_reset(cx_utf16_decode_state* state) CX_UTF16_NOEXCEPT;
__SIZE_TYPE__ cx_utf16_decode_pending(const cx_utf16_decode_state* state) CX_UTF16_NOEXCEPT;

void cx_utf16_encode_state_init(cx_utf16_encode_state* state) CX_UTF16_NOEXCEPT;
void cx_utf16_encode_state_reset(cx_utf16_encode_state* state) CX_UTF16_NOEXCEPT;
__SIZE_TYPE__ cx_utf16_encode_pending(const cx_utf16_encode_state* state) CX_UTF16_NOEXCEPT;

// Primitive single-scalar UTF-16 -> char32_t decode. Performs no allocations.
// Returns CX_UTF16_INCOMPLETE_SEQUENCE (with *out_consumed = 0) when src is empty
// or is a single high surrogate; returns CX_UTF16_INVALID_SEQUENCE (with
// *out_consumed at the first invalid code unit) when malformed.
cx_utf16_status cx_utf16_decode_scalar(
	const cx_char16_t* src,
	__SIZE_TYPE__ src_len,
	cx_char32_t* out_scalar,
	__SIZE_TYPE__* out_consumed) CX_UTF16_NOEXCEPT;

// Primitive single-scalar char32_t -> UTF-16 encode. Writes no partial code units
// on CX_UTF16_OUTPUT_TOO_SMALL or CX_UTF16_INVALID_SEQUENCE.
cx_utf16_status cx_utf16_encode_scalar(
	cx_char32_t scalar,
	cx_char16_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__* out_written) CX_UTF16_NOEXCEPT;

// Stateful streaming UTF-16 -> char32_t conversion across arbitrary buffer splits.
// Preserves a pending high surrogate in state across calls and across
// CX_UTF16_OUTPUT_TOO_SMALL. When end_of_input is non-zero, a leftover pending
// high surrogate fails with CX_UTF16_INVALID_SEQUENCE while still preserving it.
cx_utf16_status cx_utf16_to_char32_stream(
	cx_utf16_decode_state* state,
	const cx_char16_t* src,
	__SIZE_TYPE__ src_len,
	cx_char32_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__* out_consumed,
	__SIZE_TYPE__* out_written,
	int end_of_input) CX_UTF16_NOEXCEPT;

// Checks end-of-stream state after chunked decoding. Returns
// CX_UTF16_INVALID_SEQUENCE if a pending high surrogate remains in state.
cx_utf16_status cx_utf16_decode_finish(cx_utf16_decode_state* state) CX_UTF16_NOEXCEPT;

// Bounded one-shot UTF-16 -> char32_t conversion.
cx_utf16_status cx_utf16_to_char32(
	const cx_char16_t* src,
	__SIZE_TYPE__ src_len,
	cx_char32_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__* out_consumed,
	__SIZE_TYPE__* out_written) CX_UTF16_NOEXCEPT;

// Stateful streaming char32_t -> UTF-16 conversion across small output buffers.
// If an output buffer ends mid-surrogate-pair, the trailing low surrogate is
// preserved in state and CX_UTF16_OUTPUT_TOO_SMALL is returned.
cx_utf16_status cx_char32_to_utf16_stream(
	cx_utf16_encode_state* state,
	const cx_char32_t* src,
	__SIZE_TYPE__ src_len,
	cx_char16_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__* out_consumed,
	__SIZE_TYPE__* out_written) CX_UTF16_NOEXCEPT;

// Flushes any buffered partial UTF-16 code unit remaining in encode state.
cx_utf16_status cx_utf16_encode_flush(
	cx_utf16_encode_state* state,
	cx_char16_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__* out_written) CX_UTF16_NOEXCEPT;

// Bounded one-shot char32_t -> UTF-16 conversion. Never writes a partial high
// surrogate for a supplementary scalar that does not fully fit in dst.
cx_utf16_status cx_char32_to_utf16(
	const cx_char32_t* src,
	__SIZE_TYPE__ src_len,
	cx_char16_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__* out_consumed,
	__SIZE_TYPE__* out_written) CX_UTF16_NOEXCEPT;

// Bounded validation and size measurement helpers (no allocation).
cx_utf16_status cx_utf16_count_scalars(
	const cx_char16_t* src,
	__SIZE_TYPE__ src_len,
	__SIZE_TYPE__* out_count) CX_UTF16_NOEXCEPT;

cx_utf16_status cx_char32_utf16_size(
	const cx_char32_t* src,
	__SIZE_TYPE__ src_len,
	__SIZE_TYPE__* out_units) CX_UTF16_NOEXCEPT;

#ifdef __cplusplus
}
#endif
#undef CX_UTF16_NOEXCEPT

#ifdef __cplusplus
namespace cx {

using utf16_status = cx_utf16_status;
using utf16_decode_state = cx_utf16_decode_state;
using utf16_encode_state = cx_utf16_encode_state;

constexpr bool is_valid_utf16_scalar(char32_t scalar) noexcept
{
	return scalar <= static_cast<char32_t>(0xD7FFu) ||
		(scalar >= static_cast<char32_t>(0xE000u) && scalar <= static_cast<char32_t>(0x10FFFFu));
}

constexpr bool is_utf16_high_surrogate(char16_t unit) noexcept
{
	return unit >= static_cast<char16_t>(0xD800u) && unit <= static_cast<char16_t>(0xDBFFu);
}

constexpr bool is_utf16_low_surrogate(char16_t unit) noexcept
{
	return unit >= static_cast<char16_t>(0xDC00u) && unit <= static_cast<char16_t>(0xDFFFu);
}

constexpr bool is_utf16_surrogate(char16_t unit) noexcept
{
	return unit >= static_cast<char16_t>(0xD800u) && unit <= static_cast<char16_t>(0xDFFFu);
}

constexpr __SIZE_TYPE__ utf16_encoded_size(char32_t scalar) noexcept
{
	if (!is_valid_utf16_scalar(scalar))
		return 0;
	return scalar <= static_cast<char32_t>(0xFFFFu) ? 1 : 2;
}

inline void utf16_decode_state_init(utf16_decode_state& state) noexcept
{
	cx_utf16_decode_state_init(&state);
}

inline void utf16_decode_state_reset(utf16_decode_state& state) noexcept
{
	cx_utf16_decode_state_reset(&state);
}

inline __SIZE_TYPE__ utf16_decode_pending(const utf16_decode_state& state) noexcept
{
	return cx_utf16_decode_pending(&state);
}

inline void utf16_encode_state_init(utf16_encode_state& state) noexcept
{
	cx_utf16_encode_state_init(&state);
}

inline void utf16_encode_state_reset(utf16_encode_state& state) noexcept
{
	cx_utf16_encode_state_reset(&state);
}

inline __SIZE_TYPE__ utf16_encode_pending(const utf16_encode_state& state) noexcept
{
	return cx_utf16_encode_pending(&state);
}

inline utf16_status decode_utf16_scalar(
	const char16_t* src,
	__SIZE_TYPE__ src_len,
	char32_t& out_scalar,
	__SIZE_TYPE__& out_consumed) noexcept
{
	return cx_utf16_decode_scalar(src, src_len, &out_scalar, &out_consumed);
}

inline utf16_status encode_utf16_scalar(
	char32_t scalar,
	char16_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__& out_written) noexcept
{
	return cx_utf16_encode_scalar(scalar, dst, dst_cap, &out_written);
}

inline utf16_status utf16_to_char32(
	const char16_t* src,
	__SIZE_TYPE__ src_len,
	char32_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__& out_consumed,
	__SIZE_TYPE__& out_written) noexcept
{
	return cx_utf16_to_char32(src, src_len, dst, dst_cap, &out_consumed, &out_written);
}

inline utf16_status utf16_to_char32(
	utf16_decode_state& state,
	const char16_t* src,
	__SIZE_TYPE__ src_len,
	char32_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__& out_consumed,
	__SIZE_TYPE__& out_written,
	bool end_of_input = false) noexcept
{
	return cx_utf16_to_char32_stream(
		&state,
		src,
		src_len,
		dst,
		dst_cap,
		&out_consumed,
		&out_written,
		end_of_input ? 1 : 0);
}

inline utf16_status utf16_decode_finish(utf16_decode_state& state) noexcept
{
	return cx_utf16_decode_finish(&state);
}

inline utf16_status char32_to_utf16(
	const char32_t* src,
	__SIZE_TYPE__ src_len,
	char16_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__& out_consumed,
	__SIZE_TYPE__& out_written) noexcept
{
	return cx_char32_to_utf16(src, src_len, dst, dst_cap, &out_consumed, &out_written);
}

inline utf16_status char32_to_utf16(
	utf16_encode_state& state,
	const char32_t* src,
	__SIZE_TYPE__ src_len,
	char16_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__& out_consumed,
	__SIZE_TYPE__& out_written) noexcept
{
	return cx_char32_to_utf16_stream(
		&state,
		src,
		src_len,
		dst,
		dst_cap,
		&out_consumed,
		&out_written);
}

inline utf16_status utf16_encode_flush(
	utf16_encode_state& state,
	char16_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__& out_written) noexcept
{
	return cx_utf16_encode_flush(&state, dst, dst_cap, &out_written);
}

inline utf16_status utf16_count_scalars(
	const char16_t* src,
	__SIZE_TYPE__ src_len,
	__SIZE_TYPE__& out_count) noexcept
{
	return cx_utf16_count_scalars(src, src_len, &out_count);
}

inline utf16_status char32_utf16_size(
	const char32_t* src,
	__SIZE_TYPE__ src_len,
	__SIZE_TYPE__& out_units) noexcept
{
	return cx_char32_utf16_size(src, src_len, &out_units);
}

} // namespace cx
#endif
