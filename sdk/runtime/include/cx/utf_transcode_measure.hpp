// SPDX-License-Identifier: Apache-2.0
#pragma once

namespace cx {

using utf_measure_size = __SIZE_TYPE__;

enum class utf_measure_status {
    ok,
    invalid_sequence,
    incomplete_sequence,
    invalid_argument,
    size_overflow
};

struct utf_measure_result {
    utf_measure_status status;
    // Number of destination code units required for the valid source prefix.
    utf_measure_size size;
    // Absolute source code-unit offset of the error. On success, src_len.
    utf_measure_size error_offset;
};

// Measure without allocating or writing a destination buffer. A null source
// is permitted when src_len is zero. UTF-8 lengths and offsets are in bytes.
utf_measure_result measure_utf8_to_utf16(const char* src, utf_measure_size src_len) noexcept;

// UTF-16 lengths and offsets are in char16_t code units. No terminator is counted.
utf_measure_result measure_utf16_to_utf8(const char16_t* src, utf_measure_size src_len) noexcept;

} // namespace cx
