#include "wide_number_calls.hpp"
#include "test_support.hpp"

#include <gtest/gtest.h>
#include <array>
#include <limits>
#include <string_view>
#include <vector>

namespace cxc::interpret {
namespace {

Address wide_text(Memory& memory, std::string_view text, unsigned width) {
    std::vector<std::uint8_t> bytes((text.size() + 1) * width, 0);
    for (std::size_t i = 0; i < text.size(); ++i)
        bytes[i * width] = static_cast<std::uint8_t>(text[i]);
    auto allocation = memory.allocate(bytes.size());
    EXPECT_TRUE(allocation);
    if (!allocation) return {};
    EXPECT_TRUE(memory.write_bytes(*allocation, bytes));
    return *allocation;
}
void expect_end(Memory& memory, Address end, unsigned char expected) {
    auto byte = memory.load(end, lowir::TypeKind::U8);
    ASSERT_TRUE(byte);
    EXPECT_EQ(byte->bits, expected);
}

TEST(WideNumberCalls, BothCodeUnitWidthsRecognizePrefixesAndOriginalNoConversionEnd) {
    for (unsigned bytes : {2u, 4u}) {
        Memory memory;
        auto source = wide_text(memory, " \t-0x7fZ", bytes);
        auto result = wide_wcstol(memory, source, 0, bytes, 32);
        ASSERT_TRUE(result);
        EXPECT_EQ(result->status, NumberParseStatus::ok);
        EXPECT_EQ(result->bits, UINT64_C(0xffffff81));
        expect_end(memory, result->end, 'Z');
        EXPECT_EQ(result->end.offset - source.offset, 7u * bytes);

        auto octal = wide_wcstoul(memory, wide_text(memory, "078", bytes), 0, bytes, 32);
        ASSERT_TRUE(octal);
        EXPECT_EQ(octal->bits, 7u);
        expect_end(memory, octal->end, '8');
        auto prefix = wide_wcstol(memory, wide_text(memory, "0x!", bytes), 16, bytes, 32);
        ASSERT_TRUE(prefix);
        EXPECT_EQ(prefix->bits, 0u);
        expect_end(memory, prefix->end, 'x');

        const auto absent = wide_text(memory, "  -!", bytes);
        auto no_digits = wide_wcstol(memory, absent, 10, bytes, 32);
        ASSERT_TRUE(no_digits);
        EXPECT_EQ(no_digits->status, NumberParseStatus::no_conversion);
        EXPECT_EQ(no_digits->end.allocation, absent.allocation);
        EXPECT_EQ(no_digits->end.offset, absent.offset);
    }
}

TEST(WideNumberCalls, SaturatesSignedAndUnsignedRangesButConsumesAllDigits) {
    for (unsigned bytes : {2u, 4u}) {
        Memory memory;
        auto minimum = wide_wcstoll(memory, wide_text(memory, "-9223372036854775808!", bytes), 10, bytes, 64);
        ASSERT_TRUE(minimum);
        EXPECT_EQ(minimum->status, NumberParseStatus::ok);
        EXPECT_EQ(minimum->bits, UINT64_C(1) << 63);
        auto positive = wide_wcstoll(memory, wide_text(memory, "9223372036854775808123!", bytes), 10, bytes, 64);
        ASSERT_TRUE(positive);
        EXPECT_EQ(positive->status, NumberParseStatus::out_of_range);
        EXPECT_EQ(positive->bits, UINT64_C(0x7fffffffffffffff));
        expect_end(memory, positive->end, '!');
        auto negative = wide_wcstoll(memory, wide_text(memory, "-9223372036854775809123!", bytes), 10, bytes, 64);
        ASSERT_TRUE(negative);
        EXPECT_EQ(negative->status, NumberParseStatus::out_of_range);
        EXPECT_EQ(negative->bits, UINT64_C(1) << 63);
        expect_end(memory, negative->end, '!');
        auto maximum = wide_wcstoull(memory, wide_text(memory, "18446744073709551615", bytes), 10, bytes, 64);
        ASSERT_TRUE(maximum);
        EXPECT_EQ(maximum->status, NumberParseStatus::ok);
        EXPECT_EQ(maximum->bits, std::numeric_limits<std::uint64_t>::max());
        auto modulo = wide_wcstoul(memory, wide_text(memory, "-1!", bytes), 10, bytes, 8);
        ASSERT_TRUE(modulo);
        EXPECT_EQ(modulo->bits, 255u);
        auto overflow = wide_wcstoul(memory, wide_text(memory, "-256!", bytes), 10, bytes, 8);
        ASSERT_TRUE(overflow);
        EXPECT_EQ(overflow->status, NumberParseStatus::out_of_range);
        EXPECT_EQ(overflow->bits, 255u);
        expect_end(memory, overflow->end, '!');
    }
}

TEST(WideNumberCalls, RejectsInvalidRepresentationAndPropagatesMemoryLifetimes) {
    Memory memory;
    const auto source = wide_text(memory, "1", 2);
    auto base = wide_wcstol(memory, source, 1, 2, 32);
    ASSERT_TRUE(base);
    EXPECT_EQ(base->status, NumberParseStatus::invalid_base);
    auto unit = wide_wcstol(memory, source, 10, 3, 32);
    ASSERT_TRUE(unit);
    EXPECT_EQ(unit->status, NumberParseStatus::invalid_width);
    auto width = wide_wcstoul(memory, source, 10, 2, 65);
    ASSERT_TRUE(width);
    EXPECT_EQ(width->status, NumberParseStatus::invalid_width);

    auto truncated = memory.allocate(2);
    ASSERT_TRUE(truncated);
    const std::array<std::uint8_t, 2> digit{'7', 0};
    ASSERT_TRUE(memory.write_bytes(*truncated, digit));
    EXPECT_FALSE(wide_wcstol(memory, *truncated, 10, 2, 32));
    auto uninitialized = memory.allocate(4);
    ASSERT_TRUE(uninitialized);
    auto unread = wide_wcstol(memory, *uninitialized, 10, 4, 32);
    ASSERT_FALSE(unread);
    EXPECT_EQ(unread.error.code, ErrorCode::uninitialized);
    ASSERT_TRUE(memory.release(source));
    EXPECT_FALSE(wide_wcstol(memory, source, 10, 2, 32));
}

TEST(WideNumberCalls, NonAsciiUnitEndsParsingAndEndPointerRetainsSymbolicIdentity) {
    Memory memory;
    auto source = wide_text(memory, "42?", 4);
    auto suffix = memory.advance(source, 8);
    ASSERT_TRUE(suffix);
    ASSERT_TRUE(memory.store(*suffix, Scalar{lowir::TypeKind::U32, 0x03bb}));
    auto result = wide_wcstol(memory, source, 10, 4, 64);
    ASSERT_TRUE(result);
    EXPECT_EQ(result->bits, 42u);
    EXPECT_EQ(result->end.offset, suffix->offset);
    auto end_cell = memory.allocate(memory.pointer_width());
    ASSERT_TRUE(end_cell);
    ASSERT_TRUE(memory.store_pointer(*end_cell, result->end));
    auto read_back = memory.load_pointer(*end_cell);
    ASSERT_TRUE(read_back);
    EXPECT_EQ(read_back->allocation, source.allocation);
    EXPECT_EQ(read_back->generation, source.generation);
    EXPECT_EQ(read_back->offset, suffix->offset);
}

TEST(WideNumberCalls, NormalEngineCallWritesTheFirstUnconsumedWideAddress) {
    test::Parsed input(
        "declare function @malloc(%n : u64) -> ptr\n"
        "declare function @wcstol(%s : ptr, %end : ptr, %base : i32) -> i64\n"
        "function @entry() -> i64 {\nblock ^entry:\n"
        "%text = call ptr @malloc(16)\n"
        "%second = index i32 %text, 1\n"
        "%third = index i32 %text, 2\n"
        "%fourth = index i32 %text, 3\n"
        "store i32 52, %text\nstore i32 50, %second\n"
        "store i32 33, %third\nstore i32 0, %fourth\n"
        "%cell = call ptr @malloc(8)\n"
        "%value = call i64 @wcstol(%text, %cell, 10)\n"
        "%end = load ptr %cell\n%suffix = load i64 %end\n"
        "%sum = binary add i64 %value, %suffix\nreturn i64 %sum\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto result = Engine(input.program).run("entry");
    ASSERT_TRUE(result) << result.error.message;
    ASSERT_NE(test::scalar(result), nullptr);
    EXPECT_EQ(signed_value(*test::scalar(result)), 42 + 33);
}
}
}
