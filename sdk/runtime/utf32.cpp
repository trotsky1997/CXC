// SPDX-License-Identifier: Apache-2.0
#include "cx/utf32.hpp"
namespace {
using usize = __SIZE_TYPE__;
template<class Scalar> cx_utf_result decode(const char* input, usize bytes,
                                             Scalar* output, usize capacity) noexcept {
    if ((!input && bytes) || (!output && capacity)) return {CX_UTF_INVALID_INPUT, 0, 0, 0};
    usize offset = 0, written = 0, required = 0;
    bool short_output = false;
    while (offset < bytes) {
        unsigned scalar;
        const auto one = cx_utf8_decode_one(input + offset, bytes - offset, &scalar);
        if (one.status != CX_UTF_OK) return {CX_UTF_INVALID_INPUT, offset, written, required};
        if (required == static_cast<usize>(-1)) return {CX_UTF_INVALID_INPUT, offset, written, required};
        ++required;
        if (!short_output && written < capacity) output[written++] = static_cast<Scalar>(scalar);
        else short_output = true;
        offset += one.consumed;
    }
    return {short_output ? CX_UTF_OUTPUT_TOO_SMALL : CX_UTF_OK, bytes, written, required};
}
template<class Scalar> cx_utf_result encode(const Scalar* input, usize scalars,
                                             char* output, usize capacity) noexcept {
    if ((!input && scalars) || (!output && capacity)) return {CX_UTF_INVALID_INPUT, 0, 0, 0};
    usize offset = 0, written = 0, required = 0;
    bool short_output = false;
    while (offset < scalars) {
        const unsigned scalar = static_cast<unsigned>(input[offset]);
        if (scalar > 0x10ffff || (scalar >= 0xd800 && scalar <= 0xdfff))
            return {CX_UTF_INVALID_INPUT, offset, written, required};
        const usize count = scalar < 0x80 ? 1 : scalar < 0x800 ? 2 : scalar < 0x10000 ? 3 : 4;
        if (required > static_cast<usize>(-1) - count)
            return {CX_UTF_INVALID_INPUT, offset, written, required};
        required += count;
        if (!short_output && count <= capacity - written) {
            if (count == 1) output[written++] = static_cast<char>(scalar);
            else {
                const unsigned prefix = count == 2 ? 0xc0 : count == 3 ? 0xe0 : 0xf0;
                output[written++] = static_cast<char>(prefix | (scalar >> (6 * (count - 1))));
                for (usize i = count - 1; i > 0; --i)
                    output[written++] = static_cast<char>(0x80 | ((scalar >> (6 * (i - 1))) & 0x3f));
            }
        } else short_output = true;
        ++offset;
    }
    return {short_output ? CX_UTF_OUTPUT_TOO_SMALL : CX_UTF_OK, scalars, written, required};
}
}
extern "C" cx_utf_result cx_utf8_to_utf32(const char* input, usize bytes,
                                          unsigned* output, usize capacity) noexcept {
    return decode(input, bytes, output, capacity);
}
extern "C" cx_utf_result cx_utf32_to_utf8(const unsigned* input, usize scalars,
                                          char* output, usize capacity) noexcept {
    return encode(input, scalars, output, capacity);
}
namespace cx::text {
cx_utf_result utf8_to_utf32(const char* input, usize bytes, char32_t* output, usize capacity) noexcept {
    return decode(input, bytes, output, capacity);
}
cx_utf_result utf32_to_utf8(const char32_t* input, usize scalars, char* output, usize capacity) noexcept {
    return encode(input, scalars, output, capacity);
}
}
