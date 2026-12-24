// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "utf8.hpp"

// Explicit ranges: no NUL scanning, BOM insertion/removal, locale, or
// replacement characters. UTF-32 is a sequence of Unicode scalar values;
// surrogates and values above U+10FFFF are invalid. Embedded U+0000 is data.
// On short output, write only a complete prefix and compute the full required
// count. On invalid input, consumed/required identify the valid prefix.
extern "C" cx_utf_result cx_utf8_to_utf32(const char* input, __SIZE_TYPE__ input_bytes,
                                          unsigned* output, __SIZE_TYPE__ output_scalars) noexcept;
extern "C" cx_utf_result cx_utf32_to_utf8(const unsigned* input, __SIZE_TYPE__ input_scalars,
                                          char* output, __SIZE_TYPE__ output_bytes) noexcept;
namespace cx::text {
// Typed C++ forms for u32string/span<char32_t> storage. No reinterpret_cast
// between distinct unsigned and char32_t object representations is needed.
cx_utf_result utf8_to_utf32(const char* input, __SIZE_TYPE__ input_bytes,
                           char32_t* output, __SIZE_TYPE__ output_scalars) noexcept;
cx_utf_result utf32_to_utf8(const char32_t* input, __SIZE_TYPE__ input_scalars,
                           char* output, __SIZE_TYPE__ output_bytes) noexcept;
}
