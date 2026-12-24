#include "format_calls.hpp"
#include "host_io.hpp"
#include "test_support.hpp"

namespace cxc::interpret {
using namespace test;
namespace {
Result<Address> text(Memory& memory, std::string_view value, bool terminate=true) {
    std::vector<std::uint8_t> data(value.begin(), value.end());
    if (terminate) data.push_back(0);
    auto address = memory.allocate(data.size());
    if (!address) return address;
    auto written = memory.write_bytes(*address, data);
    if (!written) return Result<Address>::failure(written.error);
    return address;
}
}
TEST(FormatCalls, IntegersCharactersStringsAndEscapes) {
    Memory memory;
    auto format = text(memory, "%d %u %x %c %.3s %%");
    auto value = text(memory, "hello");
    ASSERT_TRUE(format); ASSERT_TRUE(value);
    const std::vector<RuntimeValue> arguments{
        integer(K::I32, static_cast<std::uint32_t>(-12)), integer(K::U32, 42),
        integer(K::U32, 42), integer(K::I32, 65), *value};
    auto result = format_call(memory, *format, arguments, 64);
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(*result, "-12 42 2a A hel %");
}
TEST(FormatCalls, WidthPrecisionAndBoundedSource) {
    Memory memory;
    auto format = text(memory, "%5.3d:%.2s");
    auto value = text(memory, "ab", false);
    ASSERT_TRUE(format); ASSERT_TRUE(value);
    auto result = format_call(memory, *format, {integer(K::I32, 7), *value}, 16);
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(*result, "  007:ab");
    auto too_small = format_call(memory, *format, {integer(K::I32, 7), *value}, 6);
    EXPECT_FALSE(too_small);
    EXPECT_EQ(too_small.error.code, ErrorCode::limit);
}
TEST(FormatCalls, RejectsMissingNulAndUnsupportedConversions) {
    Memory memory;
    auto no_nul = text(memory, "abcd", false);
    auto format = text(memory, "%n");
    ASSERT_TRUE(no_nul); ASSERT_TRUE(format);
    EXPECT_FALSE(format_call(memory, *no_nul, {}, 16));
    auto rejected = format_call(memory, *format, {}, 16);
    EXPECT_FALSE(rejected); EXPECT_EQ(rejected.error.code, ErrorCode::unsupported);
}
TEST(FormatCalls, HostOutputUsesConfiguredBudgetAndReturnsLength) {
    Memory memory;
    auto format = text(memory, "value=%d");
    ASSERT_TRUE(format);
    std::string output;
    HostIO io([&](std::uint8_t byte) {
        output.push_back(static_cast<char>(byte));
        return Result<bool>::success(true);
    }, {}, 8);
    auto result = io.dispatch("printf", {*format, integer(K::I32, 42)}, memory);
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(signed_value(std::get<Scalar>(*result)), 8);
    EXPECT_EQ(output, "value=42");
    EXPECT_FALSE(io.dispatch("printf", {*format, integer(K::I32, 1)}, memory));
}
}
