// SPDX-License-Identifier: Apache-2.0
#include "cx/utf_transcode_measure.hpp"
#include "cx/utf_scalar_stream.hpp"
#include "cx/utf8_scalar_conversion.hpp"
#include "cx/utf16_scalar_conversion.hpp"

namespace {

int failures = 0;

void expect(bool condition)
{
    if (!condition)
        ++failures;
}

void check_round_trip(const char* bytes, cx::utf_measure_size byte_count,
                      const char16_t* units, cx::utf_measure_size unit_count)
{
    const auto forward = cx::measure_utf8_to_utf16(bytes, byte_count);
    const auto reverse = cx::measure_utf16_to_utf8(units, unit_count);
    expect(forward.status == cx::utf_measure_status::ok);
    expect(forward.size == unit_count && forward.error_offset == byte_count);
    expect(reverse.status == cx::utf_measure_status::ok);
    expect(reverse.size == byte_count && reverse.error_offset == unit_count);

    char16_t actual_units[128] = {};
    char actual_bytes[256] = {};
    expect(unit_count <= 128 && byte_count <= 256);
    if (unit_count > 128 || byte_count > 256)
        return;

    cx::utf8_to_utf16_state forward_state = {};
    const auto converted = cx::utf8_to_utf16_stream(
        forward_state, bytes, byte_count, actual_units, unit_count, true);
    expect(converted.status == cx::utf_stream_status::ok);
    expect(converted.consumed == byte_count && converted.written == forward.size);
    for (cx::utf_measure_size i = 0; i < unit_count; ++i)
        expect(actual_units[i] == units[i]);

    cx::utf16_to_utf8_state reverse_state = {};
    const auto restored = cx::utf16_to_utf8_stream(
        reverse_state, units, unit_count, actual_bytes, byte_count, true);
    expect(restored.status == cx::utf_stream_status::ok);
    expect(restored.consumed == unit_count && restored.written == reverse.size);
    for (cx::utf_measure_size i = 0; i < byte_count; ++i)
        expect(actual_bytes[i] == bytes[i]);
}

void check_bad_utf8(const char* src, cx::utf_measure_size len,
                    cx::utf_measure_size prefix, cx::utf_measure_size prefix_size)
{
    const auto result = cx::measure_utf8_to_utf16(src, len);
    char32_t scalar = 0;
    cx::utf_measure_size consumed = 0;
    const auto native = cx_utf8_decode_scalar(src + prefix, len - prefix, &scalar, &consumed);
    expect(native == CX_UTF8_INVALID_SEQUENCE || native == CX_UTF8_INCOMPLETE_SEQUENCE);
    const auto expected = native == CX_UTF8_INCOMPLETE_SEQUENCE
        ? cx::utf_measure_status::incomplete_sequence : cx::utf_measure_status::invalid_sequence;
    expect(result.status == expected);
    expect(result.size == prefix_size);
    expect(result.error_offset == prefix + (native == CX_UTF8_INCOMPLETE_SEQUENCE ? 0 : consumed));

    char16_t dst[32] = {};
    cx::utf8_to_utf16_state state = {};
    const auto converted = cx::utf8_to_utf16_stream(state, src, len, dst, 32, true);
    expect(converted.status == cx::utf_stream_status::invalid_sequence);
    expect(converted.written == result.size);
}

void check_bad_utf16(const char16_t* src, cx::utf_measure_size len,
                     cx::utf_measure_size prefix, cx::utf_measure_size prefix_size)
{
    const auto result = cx::measure_utf16_to_utf8(src, len);
    char32_t scalar = 0;
    cx::utf_measure_size consumed = 0;
    const auto native = cx_utf16_decode_scalar(src + prefix, len - prefix, &scalar, &consumed);
    expect(native == CX_UTF16_INVALID_SEQUENCE || native == CX_UTF16_INCOMPLETE_SEQUENCE);
    const auto expected = native == CX_UTF16_INCOMPLETE_SEQUENCE
        ? cx::utf_measure_status::incomplete_sequence : cx::utf_measure_status::invalid_sequence;
    expect(result.status == expected);
    expect(result.size == prefix_size);
    expect(result.error_offset == prefix + (native == CX_UTF16_INCOMPLETE_SEQUENCE ? 0 : consumed));

    char dst[64] = {};
    cx::utf16_to_utf8_state state = {};
    const auto converted = cx::utf16_to_utf8_stream(state, src, len, dst, 64, true);
    expect(converted.status == cx::utf_stream_status::invalid_sequence);
    expect(converted.written == result.size);
}

} // namespace

int main()
{
    check_round_trip(nullptr, 0, nullptr, 0);
    const char ascii[] = {'C', 'X', '\0', 'C', 'X', 'C'};
    const char16_t ascii16[] = {u'C', u'X', u'\0', u'C', u'X', u'C'};
    check_round_trip(ascii, sizeof(ascii), ascii16, sizeof(ascii16) / sizeof(ascii16[0]));

    // Boundary scalars, including both ends of the supplementary range.
    const char mixed[] = {
        '\x7f', '\xc2', '\x80', '\xdf', '\xbf', '\xe0', '\xa0', '\x80',
        '\xed', '\x9f', '\xbf', '\xee', '\x80', '\x80', '\xef', '\xbf', '\xbf',
        '\xf0', '\x90', '\x80', '\x80', '\xf4', '\x8f', '\xbf', '\xbf'};
    const char16_t mixed16[] = {
        0x7f, 0x80, 0x7ff, 0x800, 0xd7ff, 0xe000, 0xffff, 0xd800, 0xdc00, 0xdbff, 0xdfff};
    check_round_trip(mixed, sizeof(mixed), mixed16, sizeof(mixed16) / sizeof(mixed16[0]));

    const char local[] = {'A', '\xf0', '\x9f', '\x98', '\x80', '\xc0', '\xaf'};
    check_bad_utf8(local, sizeof(local), 5, 3);
    const char bad[][4] = {
        {'\x80', 0, 0, 0}, {'\xc0', '\xaf', 0, 0}, {'\xe0', '\x80', '\x80', 0},
        {'\xed', '\xa0', '\x80', 0}, {'\xf4', '\x90', '\x80', '\x80'},
        {'\xf5', '\x80', '\x80', '\x80'}, {'\xe2', 'A', '\x80', 0},
        {'\xf0', '\x90', 'A', '\x80'}};
    const cx::utf_measure_size lengths[] = {1, 2, 3, 3, 4, 4, 3, 4};
    for (cx::utf_measure_size i = 0; i < sizeof(lengths) / sizeof(lengths[0]); ++i)
        check_bad_utf8(bad[i], lengths[i], 0, 0);
    const char truncated[] = {'x', '\xe2', '\x82'};
    check_bad_utf8(truncated, sizeof(truncated), 1, 1);

    const char16_t bad16[][4] = {
        {0xdc00, 0, 0, 0}, {0xdfff, 0, 0, 0}, {0xd800, u'A', 0, 0},
        {0xdbff, 0xd800, 0, 0}, {0xd800, 0, 0, 0}};
    const cx::utf_measure_size lengths16[] = {1, 1, 2, 2, 1};
    for (cx::utf_measure_size i = 0; i < sizeof(lengths16) / sizeof(lengths16[0]); ++i)
        check_bad_utf16(bad16[i], lengths16[i], 0, 0);
    const char16_t local16[] = {u'A', 0xd83d, 0xde00, 0xdc00};
    check_bad_utf16(local16, sizeof(local16) / sizeof(local16[0]), 3, 5);
    expect(cx::measure_utf8_to_utf16(nullptr, 1).status == cx::utf_measure_status::invalid_argument);
    expect(cx::measure_utf16_to_utf8(nullptr, 1).status == cx::utf_measure_status::invalid_argument);
    return failures == 0 ? 0 : 1;
}
