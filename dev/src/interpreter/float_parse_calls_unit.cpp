#include "float_parse_calls.hpp"

#include <gtest/gtest.h>
#include <cstdint>
#include <cstring>
#include <string>

namespace cxc { namespace interpret {
namespace {

Address put_text(Memory& memory, const std::string& text) {
    auto allocation = memory.allocate(text.size() + 1);
    EXPECT_TRUE(allocation);
    if (!allocation) return {};
    std::vector<std::uint8_t> bytes(text.begin(), text.end());
    bytes.push_back(0);
    auto written = memory.write_bytes(*allocation, bytes);
    EXPECT_TRUE(written);
    return *allocation;
}

TEST(FloatParseCalls, ParsesWhitespaceDecimalExponentAndEnd) {
    Memory memory;
    const auto source = put_text(memory, "  -12.5e+1tail");
    auto parsed = number_strtod(memory, source);
    ASSERT_TRUE(parsed);
    EXPECT_EQ(parsed->status, FloatParseStatus::ok);
    EXPECT_EQ(parsed->value.kind, lowir::TypeKind::F64);
    EXPECT_DOUBLE_EQ(float_value(parsed->value), -125.0);
    auto tail = memory.advance(source, 9);
    ASSERT_TRUE(tail);
    EXPECT_EQ(parsed->end, *tail);
}

TEST(FloatParseCalls, F32RoundsToTargetAndParsesInfinityNan) {
    Memory memory;
    auto source = put_text(memory, "1.25x");
    auto parsed = number_strtof(memory, source);
    ASSERT_TRUE(parsed);
    EXPECT_EQ(parsed->value.kind, lowir::TypeKind::F32);
    EXPECT_FLOAT_EQ(static_cast<float>(float_value(parsed->value)), 1.25f);
    source = put_text(memory, "-infinity!");
    parsed = number_strtod(memory, source);
    ASSERT_TRUE(parsed);
    EXPECT_EQ(parsed->status, FloatParseStatus::ok);
    EXPECT_TRUE(std::isinf(float_value(parsed->value)));
    EXPECT_LT(float_value(parsed->value), 0.0);
    source = put_text(memory, "nan(payload)");
    parsed = number_strtod(memory, source);
    ASSERT_TRUE(parsed);
    EXPECT_TRUE(std::isnan(float_value(parsed->value)));
}

TEST(FloatParseCalls, NoConversionAndInvalidWidthPreserveSource) {
    Memory memory;
    auto source = put_text(memory, "  +xyz");
    auto parsed = parse_float(memory, source, 64);
    ASSERT_TRUE(parsed);
    EXPECT_EQ(parsed->status, FloatParseStatus::no_conversion);
    EXPECT_EQ(parsed->end, source);
    parsed = parse_float(memory, source, 16);
    ASSERT_TRUE(parsed);
    EXPECT_EQ(parsed->status, FloatParseStatus::invalid_width);
    EXPECT_EQ(parsed->end, source);
}

TEST(FloatParseCalls, ReportsMemoryFailuresAndBoundedScan) {
    Memory memory;
    auto allocation = memory.allocate(3);
    ASSERT_TRUE(allocation);
    const std::uint8_t partial[] = {'1', '.', '2'};
    ASSERT_TRUE(memory.write_bytes(*allocation, partial));
    auto parsed = number_strtod(memory, *allocation);
    EXPECT_FALSE(parsed);
    EXPECT_EQ(parsed.error.code, ErrorCode::invalid_address);

    Memory bounded(MemoryLimits{4, 10});
    auto full = bounded.allocate(4);
    ASSERT_TRUE(full);
    const std::uint8_t no_nul[] = {'1', '2', '3', '4'};
    ASSERT_TRUE(bounded.write_bytes(*full, no_nul));
    parsed = number_strtod(bounded, *full);
    EXPECT_FALSE(parsed);
    EXPECT_EQ(parsed.error.code, ErrorCode::bounds);
}

} } // namespace cxc::interpret
