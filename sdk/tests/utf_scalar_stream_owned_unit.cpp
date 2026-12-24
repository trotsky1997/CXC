// SPDX-License-Identifier: Apache-2.0
#include "cx/utf_scalar_stream.hpp"

namespace {
using cx::utf_stream_status;

bool split_surrogate() noexcept {
    cx::utf16_to_utf8_state state{};
    const char16_t first[] = {u'A', 0xD83D};
    const char16_t second[] = {0xDE00, u'B'};
    char out[8]{};
    auto r = cx::utf16_to_utf8_stream(state, first, 2, out, 8);
    if (r.status != utf_stream_status::ok || r.consumed != 2 ||
        r.written != 1 || out[0] != 'A') return false;
    r = cx::utf16_to_utf8_stream(state, second, 2, out, 3, true);
    if (r.status != utf_stream_status::output_too_small || r.consumed || r.written) return false;
    r = cx::utf16_to_utf8_stream(state, second, 2, out, 8, true);
    return r.status == utf_stream_status::ok && r.consumed == 2 && r.written == 5 &&
        static_cast<unsigned char>(out[0]) == 0xF0 &&
        static_cast<unsigned char>(out[1]) == 0x9F &&
        static_cast<unsigned char>(out[2]) == 0x98 &&
        static_cast<unsigned char>(out[3]) == 0x80 && out[4] == 'B';
}

bool split_utf8() noexcept {
    cx::utf8_to_utf16_state state{};
    const char bytes[] = {'A', char(0xF0), char(0x9F), char(0x98), char(0x80), 'B'};
    char16_t out[4]{};
    auto r = cx::utf8_to_utf16_stream(state, bytes, 3, out, 4);
    if (r.status != utf_stream_status::ok || r.consumed != 3 ||
        r.written != 1 || out[0] != u'A') return false;
    r = cx::utf8_to_utf16_stream(state, bytes + 3, 3, out, 1, true);
    if (r.status != utf_stream_status::output_too_small || r.consumed != 1 || r.written) return false;
    r = cx::utf8_to_utf16_stream(state, bytes + 4, 2, out, 4, true);
    return r.status == utf_stream_status::ok && r.consumed == 2 && r.written == 3 &&
        out[0] == 0xD83D && out[1] == 0xDE00 && out[2] == u'B';
}

bool errors() noexcept {
    cx::utf8_to_utf16_state a{};
    const char prefix[] = {'x', char(0xE2)};
    const char bad[] = {'A'};
    char16_t dst[4]{};
    auto r = cx::utf8_to_utf16_stream(a, prefix, 2, dst, 4);
    if (r.status != utf_stream_status::ok || r.consumed != 2) return false;
    r = cx::utf8_to_utf16_stream(a, bad, 1, dst, 4, true);
    if (r.status != utf_stream_status::invalid_sequence || r.error_offset != 2 ||
        r.consumed || r.written) return false;
    r = cx::utf8_to_utf16_stream(a, nullptr, 0, dst, 4, true);
    if (r.status != utf_stream_status::invalid_sequence || r.error_offset != 1) return false;
    cx::utf16_to_utf8_state b{};
    const char16_t high[] = {u'x', 0xD800};
    char bytes[4]{};
    r = cx::utf16_to_utf8_stream(b, high, 2, bytes, 4, true);
    return r.status == utf_stream_status::invalid_sequence && r.error_offset == 1 &&
        r.consumed == 2 && r.written == 1;
}
} // namespace

int main() {
    return split_surrogate() && split_utf8() && errors() ? 0 : 1;
}
