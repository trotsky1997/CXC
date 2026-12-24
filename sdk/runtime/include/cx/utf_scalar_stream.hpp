// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "cx/utf8_scalar_conversion.hpp"
#include "cx/utf16_scalar_conversion.hpp"

namespace cx {

using utf_stream_size = __SIZE_TYPE__;

enum class utf_stream_status {
    ok,
    output_too_small,
    invalid_sequence,
    invalid_argument
};

struct utf_stream_result {
    utf_stream_status status;
    utf_stream_size consumed;
    utf_stream_size written;
    // Absolute input code-unit offset. Meaningful only for invalid_sequence.
    utf_stream_size error_offset;
};

// Zero initialization starts a new stream. Reset by assigning {}.
// Keep the state between calls and advance the input by result.consumed.
struct utf8_to_utf16_state {
    cx_utf8_decode_state decoder;
    utf_stream_size input_offset;
};

struct utf16_to_utf8_state {
    cx_utf16_decode_state decoder;
    utf_stream_size input_offset;
};

// Output contains complete scalars only. When a scalar cannot fit, its
// completing code unit remains unconsumed. Accepted prefixes stay in the decoder. Null pointers are permitted for zero-length spans.
// end_of_input checks for a truncated final scalar after all input is consumed.
// An invalid continuation is reported at its input offset. A truncated final
// scalar is reported at the offset of its first code unit.
utf_stream_result utf8_to_utf16_stream(
    utf8_to_utf16_state& state, const char* src, utf_stream_size src_len,
    char16_t* dst, utf_stream_size dst_cap, bool end_of_input = false) noexcept;

utf_stream_result utf16_to_utf8_stream(
    utf16_to_utf8_state& state, const char16_t* src, utf_stream_size src_len,
    char* dst, utf_stream_size dst_cap, bool end_of_input = false) noexcept;

} // namespace cx
