// SPDX-License-Identifier: Apache-2.0
#pragma once

// Independent, allocation-free, bounded UTF-8 <-> Unicode scalar (char32_t)
// conversion primitives and streaming state for the freestanding CX runtime.

#ifdef __cplusplus
extern "C" {
#define CX_UTF8_NOEXCEPT noexcept
using cx_char32_t = char32_t;
#else
#define CX_UTF8_NOEXCEPT
typedef __UINT32_TYPE__ cx_char32_t;
#endif

typedef enum cx_utf8_status
{
	CX_UTF8_OK = 0,
	CX_UTF8_INVALID_SEQUENCE = 1,
	CX_UTF8_OUTPUT_TOO_SMALL = 2,
	CX_UTF8_INCOMPLETE_SEQUENCE = 3,
	CX_UTF8_INVALID_ARGUMENT = 4
} cx_utf8_status;

// Streaming decoder state for UTF-8 -> char32_t split across input chunks.
// Zero-initialization represents an empty state.
typedef struct cx_utf8_decode_state
{
	__UINT8_TYPE__ bytes[4];
	__UINT8_TYPE__ pending_len;
	__UINT8_TYPE__ expected_len;
} cx_utf8_decode_state;

// Streaming encoder state for char32_t -> UTF-8 split across small output buffers.
// Zero-initialization represents an empty state.
typedef struct cx_utf8_encode_state
{
	__UINT8_TYPE__ bytes[4];
	__UINT8_TYPE__ pending_offset;
	__UINT8_TYPE__ pending_len;
} cx_utf8_encode_state;

int cx_utf8_is_valid_scalar(cx_char32_t scalar) CX_UTF8_NOEXCEPT;
__SIZE_TYPE__ cx_utf8_encoded_size(cx_char32_t scalar) CX_UTF8_NOEXCEPT;

void cx_utf8_decode_state_init(cx_utf8_decode_state* state) CX_UTF8_NOEXCEPT;
void cx_utf8_decode_state_reset(cx_utf8_decode_state* state) CX_UTF8_NOEXCEPT;
__SIZE_TYPE__ cx_utf8_decode_pending(const cx_utf8_decode_state* state) CX_UTF8_NOEXCEPT;

void cx_utf8_encode_state_init(cx_utf8_encode_state* state) CX_UTF8_NOEXCEPT;
void cx_utf8_encode_state_reset(cx_utf8_encode_state* state) CX_UTF8_NOEXCEPT;
__SIZE_TYPE__ cx_utf8_encode_pending(const cx_utf8_encode_state* state) CX_UTF8_NOEXCEPT;

// Primitive single-scalar UTF-8 -> char32_t decode. Performs no allocations.
// Returns CX_UTF8_INCOMPLETE_SEQUENCE (with *out_consumed = 0) when src is a
// valid but truncated prefix; returns CX_UTF8_INVALID_SEQUENCE (with
// *out_consumed at the first invalid byte) when malformed.
cx_utf8_status cx_utf8_decode_scalar(
	const char* src,
	__SIZE_TYPE__ src_len,
	cx_char32_t* out_scalar,
	__SIZE_TYPE__* out_consumed) CX_UTF8_NOEXCEPT;

// Primitive single-scalar char32_t -> UTF-8 encode. Writes no partial bytes on
// CX_UTF8_OUTPUT_TOO_SMALL or CX_UTF8_INVALID_SEQUENCE.
cx_utf8_status cx_utf8_encode_scalar(
	cx_char32_t scalar,
	char* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__* out_written) CX_UTF8_NOEXCEPT;

// Stateful streaming UTF-8 -> char32_t conversion across arbitrary buffer splits.
// Preserves partial bytes in state across calls and across CX_UTF8_OUTPUT_TOO_SMALL.
// When end_of_input is non-zero, leftover partial bytes fail with
// CX_UTF8_INVALID_SEQUENCE while still preserving those partial bytes in state.
cx_utf8_status cx_utf8_to_char32_stream(
	cx_utf8_decode_state* state,
	const char* src,
	__SIZE_TYPE__ src_len,
	cx_char32_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__* out_consumed,
	__SIZE_TYPE__* out_written,
	int end_of_input) CX_UTF8_NOEXCEPT;

// Checks end-of-stream state after chunked decoding. Returns
// CX_UTF8_INVALID_SEQUENCE if partial bytes remain in state (preserving them).
cx_utf8_status cx_utf8_decode_finish(cx_utf8_decode_state* state) CX_UTF8_NOEXCEPT;

// Bounded one-shot UTF-8 -> char32_t conversion.
cx_utf8_status cx_utf8_to_char32(
	const char* src,
	__SIZE_TYPE__ src_len,
	cx_char32_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__* out_consumed,
	__SIZE_TYPE__* out_written) CX_UTF8_NOEXCEPT;

// Stateful streaming char32_t -> UTF-8 conversion across small output buffers.
// If an output buffer ends mid-scalar, remaining UTF-8 bytes are preserved in
// state and CX_UTF8_OUTPUT_TOO_SMALL is returned.
cx_utf8_status cx_char32_to_utf8_stream(
	cx_utf8_encode_state* state,
	const cx_char32_t* src,
	__SIZE_TYPE__ src_len,
	char* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__* out_consumed,
	__SIZE_TYPE__* out_written) CX_UTF8_NOEXCEPT;

// Flushes any buffered partial UTF-8 bytes remaining in encode state.
cx_utf8_status cx_utf8_encode_flush(
	cx_utf8_encode_state* state,
	char* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__* out_written) CX_UTF8_NOEXCEPT;

// Bounded one-shot char32_t -> UTF-8 conversion. Never writes partial UTF-8
// bytes for a scalar that does not fully fit in dst.
cx_utf8_status cx_char32_to_utf8(
	const cx_char32_t* src,
	__SIZE_TYPE__ src_len,
	char* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__* out_consumed,
	__SIZE_TYPE__* out_written) CX_UTF8_NOEXCEPT;

// Bounded validation and size measurement helpers (no allocation).
cx_utf8_status cx_utf8_count_scalars(
	const char* src,
	__SIZE_TYPE__ src_len,
	__SIZE_TYPE__* out_count) CX_UTF8_NOEXCEPT;

cx_utf8_status cx_char32_utf8_size(
	const cx_char32_t* src,
	__SIZE_TYPE__ src_len,
	__SIZE_TYPE__* out_bytes) CX_UTF8_NOEXCEPT;

#ifdef __cplusplus
}
#endif
#undef CX_UTF8_NOEXCEPT

#ifdef __cplusplus
namespace cx {

using utf8_status = cx_utf8_status;
using utf8_decode_state = cx_utf8_decode_state;
using utf8_encode_state = cx_utf8_encode_state;

constexpr bool is_valid_unicode_scalar(char32_t scalar) noexcept
{
	return scalar <= U'\xD7FF' || (scalar >= U'\xE000' && scalar <= static_cast<char32_t>(0x10FFFFu));
}

constexpr __SIZE_TYPE__ utf8_encoded_size(char32_t scalar) noexcept
{
	if (!is_valid_unicode_scalar(scalar))
		return 0;
	if (scalar <= static_cast<char32_t>(0x7Fu))
		return 1;
	if (scalar <= static_cast<char32_t>(0x7FFu))
		return 2;
	if (scalar <= static_cast<char32_t>(0xFFFFu))
		return 3;
	return 4;
}

inline utf8_status decode_utf8_scalar(
	const char* src,
	__SIZE_TYPE__ src_len,
	char32_t& out_scalar,
	__SIZE_TYPE__& out_consumed) noexcept
{
	return cx_utf8_decode_scalar(src, src_len, &out_scalar, &out_consumed);
}

inline utf8_status encode_utf8_scalar(
	char32_t scalar,
	char* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__& out_written) noexcept
{
	return cx_utf8_encode_scalar(scalar, dst, dst_cap, &out_written);
}

inline utf8_status utf8_to_char32(
	const char* src,
	__SIZE_TYPE__ src_len,
	char32_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__& out_consumed,
	__SIZE_TYPE__& out_written) noexcept
{
	return cx_utf8_to_char32(src, src_len, dst, dst_cap, &out_consumed, &out_written);
}

inline utf8_status utf8_to_char32(
	utf8_decode_state& state,
	const char* src,
	__SIZE_TYPE__ src_len,
	char32_t* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__& out_consumed,
	__SIZE_TYPE__& out_written,
	bool end_of_input = false) noexcept
{
	return cx_utf8_to_char32_stream(
		&state,
		src,
		src_len,
		dst,
		dst_cap,
		&out_consumed,
		&out_written,
		end_of_input ? 1 : 0);
}

inline utf8_status utf8_decode_finish(utf8_decode_state& state) noexcept
{
	return cx_utf8_decode_finish(&state);
}

inline utf8_status char32_to_utf8(
	const char32_t* src,
	__SIZE_TYPE__ src_len,
	char* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__& out_consumed,
	__SIZE_TYPE__& out_written) noexcept
{
	return cx_char32_to_utf8(src, src_len, dst, dst_cap, &out_consumed, &out_written);
}

inline utf8_status char32_to_utf8(
	utf8_encode_state& state,
	const char32_t* src,
	__SIZE_TYPE__ src_len,
	char* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__& out_consumed,
	__SIZE_TYPE__& out_written) noexcept
{
	return cx_char32_to_utf8_stream(&state, src, src_len, dst, dst_cap, &out_consumed, &out_written);
}

inline utf8_status utf8_encode_flush(
	utf8_encode_state& state,
	char* dst,
	__SIZE_TYPE__ dst_cap,
	__SIZE_TYPE__& out_written) noexcept
{
	return cx_utf8_encode_flush(&state, dst, dst_cap, &out_written);
}

} // namespace cx
#endif
