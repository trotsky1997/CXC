#include "wide_float_parse_calls.hpp"

#include <cassert>
#include <gtest/gtest.h>
#include <cstdint>
#include <string_view>
#include <vector>

namespace {
using namespace cxc::interpret;

Address write_wide(Memory& memory, std::u32string_view text, unsigned width) {
    std::vector<std::uint8_t> bytes;
    for (char32_t c : text) {
        for (unsigned i = 0; i < width; ++i)
            bytes.push_back(static_cast<std::uint8_t>((static_cast<std::uint32_t>(c) >> (8 * i)) & 0xffu));
    }
    for (unsigned i = 0; i < width; ++i) bytes.push_back(0);
    auto source = memory.allocate(bytes.size());
    assert(source);
    auto written = memory.write_bytes(*source, bytes);
    assert(written);
    return *source;
}

// Compare symbolic addresses through their stored pointer representations.
void expect_address(Memory& memory, Address actual, Address source, std::int64_t offset) {
    auto expected = memory.advance(source, offset);
    assert(expected);
    auto slots = memory.allocate(2 * memory.pointer_width());
    assert(slots);
    auto second = memory.advance(*slots, static_cast<std::int64_t>(memory.pointer_width()));
    assert(second);
    auto a = memory.store_pointer(*slots, actual);
    auto b = memory.store_pointer(*second, *expected);
    assert(a && b);
    for (std::size_t i = 0; i < memory.pointer_width(); ++i) {
        auto x = memory.advance(*slots, static_cast<std::int64_t>(i));
        auto y = memory.advance(*second, static_cast<std::int64_t>(i));
        assert(x && y);
        auto xb = memory.load(*x, lowir::TypeKind::U8);
        auto yb = memory.load(*y, lowir::TypeKind::U8);
        assert(xb && yb && xb->bits == yb->bits);
    }
    auto released = memory.release(*slots);
    assert(released);
}

void expect_parse(std::u32string_view text, unsigned wide_bytes, unsigned width,
                  std::size_t consumed, FloatParseStatus status, double value) {
    Memory memory;
    Address source = write_wide(memory, text, wide_bytes);
    const auto live_before = memory.live_bytes();
    auto parsed = width == 32 ? wide_wcstof(memory, source, wide_bytes)
                              : wide_wcstod(memory, source, wide_bytes);
    assert(parsed);
    assert(memory.live_bytes() == live_before);
    assert(parsed->status == status);
    auto expected = make_float(width == 32 ? lowir::TypeKind::F32 : lowir::TypeKind::F64, value);
    assert(expected);
    assert(parsed->value.bits == expected->bits);
    expect_address(memory, parsed->end, source, static_cast<std::int64_t>(consumed * wide_bytes));
}

void test_wide_float_parsing() {
    for (unsigned wide_bytes : {2u, 4u}) {
        for (unsigned width : {32u, 64u}) {
            expect_parse(U" \t-12.5e+1tail", wide_bytes, width, 10, FloatParseStatus::ok, -125.0);
            expect_parse(U"+.5!", wide_bytes, width, 3, FloatParseStatus::ok, 0.5);
            expect_parse(U"42e+!", wide_bytes, width, 2, FloatParseStatus::ok, 42.0);
            expect_parse(U"1.e-2!", wide_bytes, width, 5, FloatParseStatus::ok, 0.01);
            expect_parse(U"  +.x", wide_bytes, width, 0, FloatParseStatus::no_conversion, 0.0);
            expect_parse(U"", wide_bytes, width, 0, FloatParseStatus::no_conversion, 0.0);
            expect_parse(U"12\u0100more", wide_bytes, width, 2, FloatParseStatus::ok, 12.0);
            expect_parse(U"\u010042", wide_bytes, width, 0, FloatParseStatus::no_conversion, 0.0);
            expect_parse(U"0x1p2", wide_bytes, width, 1, FloatParseStatus::ok, 0.0);
        }
        Memory memory;
        auto source = write_wide(memory, U"1", wide_bytes);
        auto bad_width = wide_parse_float(memory, source, wide_bytes, 80);
        assert(bad_width && bad_width->status == FloatParseStatus::invalid_width);
        expect_address(memory, bad_width->end, source, 0);
    }

    Memory memory;
    auto source = write_wide(memory, U"123", 2);
    auto bad_wide = wide_wcstof(memory, source, 1);
    assert(bad_wide && bad_wide->status == FloatParseStatus::invalid_width);
    expect_address(memory, bad_wide->end, source, 0);

    // Missing terminator and uninitialized bytes must propagate memory errors.
    auto incomplete = memory.allocate(2);
    assert(incomplete);
    const std::vector<std::uint8_t> one = {'1', 0};
    auto written = memory.write_bytes(*incomplete, one);
    assert(written);
    auto missing = wide_wcstod(memory, *incomplete, 2);
    assert(!missing);
    auto uninitialized = memory.allocate(4);
    assert(uninitialized);
    auto unreadable = wide_wcstof(memory, *uninitialized, 4);
    assert(!unreadable);
}

} // namespace

TEST(FeatureWave29, wide_float_parse_calls) {
    test_wide_float_parsing();
}
