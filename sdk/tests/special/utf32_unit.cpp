// SPDX-License-Identifier: Apache-2.0
#include <cuchar>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
int main() {
    const char encoded[] = {'A', '\0', char(0xe4), char(0xb8), char(0xad),
                            char(0xf0), char(0x9f), char(0x98), char(0x80)};
    unsigned scalar[4]{};
    auto r = cx_utf8_to_utf32(encoded, sizeof(encoded), scalar, 4);
    expect(r.status == CX_UTF_OK && r.consumed == 9 && r.written == 4 && r.required == 4);
    expect(scalar[0] == 'A' && scalar[1] == 0 && scalar[2] == 0x4e2d && scalar[3] == 0x1f600);
    char out[12]{};
    r = cx_utf32_to_utf8(scalar, 4, out, sizeof(out));
    expect(r.status == CX_UTF_OK && r.consumed == 4 && r.written == 9 && r.required == 9);
    for (unsigned i = 0; i < sizeof(encoded); ++i) expect(out[i] == encoded[i]);
    r = cx_utf8_to_utf32(encoded, sizeof(encoded), scalar, 1);
    expect(r.status == CX_UTF_OUTPUT_TOO_SMALL && r.consumed == 9 && r.written == 1 && r.required == 4);
    r = cx_utf8_to_utf32(encoded, sizeof(encoded), nullptr, 0);
    expect(r.status == CX_UTF_OUTPUT_TOO_SMALL && r.written == 0 && r.required == 4);
    const unsigned pair[] = {'x', 0x1f600};
    out[1] = '#';
    r = cx_utf32_to_utf8(pair, 2, out, 4);
    expect(r.status == CX_UTF_OUTPUT_TOO_SMALL && r.consumed == 2 && r.written == 1 && r.required == 5);
    expect(out[0] == 'x' && out[1] == '#'); // No partial supplementary scalar.
    const unsigned invalid_scalar[] = {'A', 0xd800};
    r = cx_utf32_to_utf8(invalid_scalar, 2, out, sizeof(out));
    expect(r.status == CX_UTF_INVALID_INPUT && r.consumed == 1 && r.written == 1 && r.required == 1);
    const unsigned too_large[] = {0x110000};
    expect(cx_utf32_to_utf8(too_large, 1, out, sizeof(out)).status == CX_UTF_INVALID_INPUT);
    const char malformed[][4] = {
        {char(0xc0),char(0x80),0,0}, // overlong
        {char(0xed),char(0xa0),char(0x80),0}, // surrogate
        {char(0xf4),char(0x90),char(0x80),char(0x80)}, // beyond U+10FFFF
        {char(0xe2),char(0x82),0,0}, // truncated
        {char(0x80),0,0,0}
    };
    const unsigned length[] = {2,3,4,2,1};
    for (unsigned i = 0; i < 5; ++i) {
        r = cx_utf8_to_utf32(malformed[i], length[i], scalar, 4);
        expect(r.status == CX_UTF_INVALID_INPUT && r.consumed == 0 && r.written == 0);
    }
    char32_t typed[4]{};
    r = cx::text::utf8_to_utf32(encoded, sizeof(encoded), typed, 4);
    expect(r.status == CX_UTF_OK && typed[2] == U'\u4e2d' && typed[3] == U'\U0001f600');
    r = cx::text::utf32_to_utf8(typed, 4, out, sizeof(out));
    expect(r.status == CX_UTF_OK && r.written == sizeof(encoded));
    for (unsigned i = 0; i < sizeof(encoded); ++i) expect(out[i] == encoded[i]);
    expect(cx_utf8_to_utf32(nullptr, 0, nullptr, 0).status == CX_UTF_OK);
    expect(cx_utf8_to_utf32(nullptr, 1, nullptr, 0).status == CX_UTF_INVALID_INPUT);
    expect(cx_utf8_to_utf32(encoded, 1, nullptr, 1).status == CX_UTF_INVALID_INPUT);
    expect(cx_utf32_to_utf8(nullptr, 0, nullptr, 0).status == CX_UTF_OK);
    return finish();
}
