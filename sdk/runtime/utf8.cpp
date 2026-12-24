// SPDX-License-Identifier: Apache-2.0
#include "include/cx/utf8.hpp"

namespace {
using size_type = __SIZE_TYPE__;
bool scalar_at(const char *input, size_type size, unsigned &scalar, size_type &count) noexcept {
    if (!size) return false;
    const auto first = static_cast<unsigned char>(input[0]);
    unsigned value;
    unsigned minimum;
    if (first < 0x80) { scalar = first; count = 1; return true; }
    if (first >= 0xc2 && first <= 0xdf) { count = 2; value = first & 0x1f; minimum = 0x80; }
    else if (first >= 0xe0 && first <= 0xef) { count = 3; value = first & 0x0f; minimum = 0x800; }
    else if (first >= 0xf0 && first <= 0xf4) { count = 4; value = first & 7; minimum = 0x10000; }
    else return false;
    if (size < count) return false;
    for (size_type i = 1; i < count; ++i) {
        const auto next = static_cast<unsigned char>(input[i]);
        if ((next & 0xc0) != 0x80) return false;
        value = (value << 6) | (next & 0x3f);
    }
    if (value < minimum || value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff)) return false;
    scalar = value;
    return true;
}
}

extern "C" cx_utf_result cx_utf8_decode_one(const char *input, size_type bytes, unsigned *scalar) noexcept {
    if (scalar) *scalar = 0;
    unsigned value = 0;
    size_type count = 0;
    if (!input || !scalar || !scalar_at(input, bytes, value, count))
        return {CX_UTF_INVALID_INPUT, 0, 0, 0};
    *scalar = value;
    return {CX_UTF_OK, count, 1, 1};
}

extern "C" cx_utf_result cx_utf8_to_utf16(const char *input, size_type bytes,
                                           unsigned short *output, size_type capacity) noexcept {
    if ((!input && bytes) || (!output && capacity)) return {CX_UTF_INVALID_INPUT, 0, 0, 0};
    size_type offset = 0, written = 0, required = 0;
    bool short_output = false;
    while (offset < bytes) {
        unsigned scalar = 0;
        size_type count = 0;
        if (!scalar_at(input + offset, bytes - offset, scalar, count))
            return {CX_UTF_INVALID_INPUT, offset, written, required};
        const size_type units = scalar < 0x10000 ? 1 : 2;
        if (required > static_cast<size_type>(-1) - units)
            return {CX_UTF_INVALID_INPUT, offset, written, required};
        required += units;
        if (!short_output && units <= capacity - written) {
            if (units == 1) output[written++] = static_cast<unsigned short>(scalar);
            else {
                scalar -= 0x10000;
                output[written++] = static_cast<unsigned short>(0xd800 + (scalar >> 10));
                output[written++] = static_cast<unsigned short>(0xdc00 + (scalar & 0x3ff));
            }
        } else short_output = true;
        offset += count;
    }
    return {short_output ? CX_UTF_OUTPUT_TOO_SMALL : CX_UTF_OK, bytes, written, required};
}

extern "C" cx_utf_result cx_utf16_to_utf8(const unsigned short *input, size_type units,
                                           char *output, size_type capacity) noexcept {
    if ((!input && units) || (!output && capacity)) return {CX_UTF_INVALID_INPUT, 0, 0, 0};
    size_type offset = 0, written = 0, required = 0;
    bool short_output = false;
    while (offset < units) {
        unsigned scalar = input[offset];
        size_type consumed = 1;
        if (scalar >= 0xd800 && scalar <= 0xdbff) {
            if (units - offset < 2 || input[offset + 1] < 0xdc00 || input[offset + 1] > 0xdfff)
                return {CX_UTF_INVALID_INPUT, offset, written, required};
            scalar = 0x10000 + ((scalar - 0xd800) << 10) + (input[offset + 1] - 0xdc00);
            consumed = 2;
        } else if (scalar >= 0xdc00 && scalar <= 0xdfff)
            return {CX_UTF_INVALID_INPUT, offset, written, required};
        const size_type count = scalar < 0x80 ? 1 : scalar < 0x800 ? 2 : scalar < 0x10000 ? 3 : 4;
        if (required > static_cast<size_type>(-1) - count)
            return {CX_UTF_INVALID_INPUT, offset, written, required};
        required += count;
        if (!short_output && count <= capacity - written) {
            if (count == 1) output[written++] = static_cast<char>(scalar);
            else {
                const unsigned prefix = count == 2 ? 0xc0 : count == 3 ? 0xe0 : 0xf0;
                output[written++] = static_cast<char>(prefix | (scalar >> (6 * (count - 1))));
                for (size_type i = count - 1; i > 0; --i)
                    output[written++] = static_cast<char>(0x80 | ((scalar >> (6 * (i - 1))) & 0x3f));
            }
        } else short_output = true;
        offset += consumed;
    }
    return {short_output ? CX_UTF_OUTPUT_TOO_SMALL : CX_UTF_OK, units, written, required};
}
