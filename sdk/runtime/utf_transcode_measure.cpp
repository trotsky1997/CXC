// SPDX-License-Identifier: Apache-2.0
#include "cx/utf_transcode_measure.hpp"
#include "cx/utf8_scalar_conversion.hpp"
#include "cx/utf16_scalar_conversion.hpp"

namespace cx {

utf_measure_result measure_utf8_to_utf16(const char* src, utf_measure_size src_len) noexcept
{
    if (!src && src_len != 0)
        return {utf_measure_status::invalid_argument, 0, 0};

    utf_measure_size offset = 0;
    utf_measure_size size = 0;
    constexpr utf_measure_size max_size = static_cast<utf_measure_size>(-1);
    while (offset < src_len) {
        cx_char32_t scalar = 0;
        utf_measure_size consumed = 0;
        const auto status = cx_utf8_decode_scalar(src + offset, src_len - offset, &scalar, &consumed);
        if (status == CX_UTF8_INCOMPLETE_SEQUENCE)
            return {utf_measure_status::incomplete_sequence, size, offset};
        if (status == CX_UTF8_INVALID_SEQUENCE)
            return {utf_measure_status::invalid_sequence, size, offset + consumed};
        if (status != CX_UTF8_OK)
            return {utf_measure_status::invalid_argument, size, offset};

        const utf_measure_size units = cx_utf16_encoded_size(scalar);
        if (units > max_size - size)
            return {utf_measure_status::size_overflow, size, offset};
        size += units;
        offset += consumed;
    }
    return {utf_measure_status::ok, size, offset};
}

utf_measure_result measure_utf16_to_utf8(const char16_t* src, utf_measure_size src_len) noexcept
{
    if (!src && src_len != 0)
        return {utf_measure_status::invalid_argument, 0, 0};

    utf_measure_size offset = 0;
    utf_measure_size size = 0;
    constexpr utf_measure_size max_size = static_cast<utf_measure_size>(-1);
    while (offset < src_len) {
        cx_char32_t scalar = 0;
        utf_measure_size consumed = 0;
        const auto status = cx_utf16_decode_scalar(src + offset, src_len - offset, &scalar, &consumed);
        if (status == CX_UTF16_INCOMPLETE_SEQUENCE)
            return {utf_measure_status::incomplete_sequence, size, offset};
        if (status == CX_UTF16_INVALID_SEQUENCE)
            return {utf_measure_status::invalid_sequence, size, offset + consumed};
        if (status != CX_UTF16_OK)
            return {utf_measure_status::invalid_argument, size, offset};

        const utf_measure_size bytes = cx_utf8_encoded_size(scalar);
        if (bytes > max_size - size)
            return {utf_measure_status::size_overflow, size, offset};
        size += bytes;
        offset += consumed;
    }
    return {utf_measure_status::ok, size, offset};
}

} // namespace cx
