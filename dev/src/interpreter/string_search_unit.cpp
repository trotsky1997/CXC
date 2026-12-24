#include "string_search.hpp"
#include "test_support.hpp"

#include <array>
#include <cstdint>
#include <limits>

namespace cxc { namespace interpret {
namespace {

using test::K;

Address make_string(Memory& memory, const char* text, std::size_t length) {
    auto allocation = memory.allocate(length + 1);
    EXPECT_TRUE(allocation) << allocation.error.message;
    if (!allocation) return {};
    std::vector<std::uint8_t> bytes;
    bytes.reserve(length + 1);
    for (std::size_t i = 0; i < length; ++i)
        bytes.push_back(static_cast<std::uint8_t>(text[i]));
    bytes.push_back(0);
    auto written = memory.write_bytes(*allocation, bytes);
    EXPECT_TRUE(written) << written.error.message;
    return *allocation;
}

std::string read_string(Memory& memory, Address address) {
    std::string result;
    for (std::size_t i = 0; i < memory.byte_limit(); ++i) {
        auto at = memory.advance(address, static_cast<std::int64_t>(i));
        EXPECT_TRUE(at) << at.error.message;
        if (!at) return result;
        auto value = memory.load(*at, K::U8);
        EXPECT_TRUE(value) << value.error.message;
        if (!value || value->bits == 0) return result;
        result.push_back(static_cast<char>(value->bits));
    }
    return result;
}

TEST(StringSearchUnit, FindsSubstringAndHandlesEmptyNeedle) {
    Memory memory;
    auto source = make_string(memory, "abcabc", 6);
    auto needle = make_string(memory, "cab", 3);
    auto found = string_strstr(memory, source, needle);
    ASSERT_TRUE(found) << found.error.message;
    auto expected = memory.advance(source, 2);
    ASSERT_TRUE(expected);
    EXPECT_EQ(found->allocation, expected->allocation);
    EXPECT_EQ(found->offset, expected->offset);

    auto empty = make_string(memory, "", 0);
    auto empty_found = string_strstr(memory, source, empty);
    ASSERT_TRUE(empty_found);
    EXPECT_EQ(empty_found->allocation, source.allocation);
    EXPECT_EQ(empty_found->offset, source.offset);
}

TEST(StringSearchUnit, SpanFunctionsRespectNulAndEmptySets) {
    Memory memory;
    auto source = make_string(memory, "aaabca", 6);
    auto accept = make_string(memory, "ab", 2);
    auto reject = make_string(memory, "c", 1);
    auto empty = make_string(memory, "", 0);
    auto prefix = string_strspn(memory, source, accept);
    auto excluded = string_strcspn(memory, source, reject);
    auto empty_prefix = string_strspn(memory, source, empty);
    auto empty_excluded = string_strcspn(memory, source, empty);
    ASSERT_TRUE(prefix); ASSERT_TRUE(excluded);
    ASSERT_TRUE(empty_prefix); ASSERT_TRUE(empty_excluded);
    EXPECT_EQ(*prefix, 4u);
    EXPECT_EQ(*excluded, 4u);
    EXPECT_EQ(*empty_prefix, 0u);
    EXPECT_EQ(*empty_excluded, 6u);
}

TEST(StringSearchUnit, StrpbrkReturnsSymbolicMatchOrNull) {
    Memory memory;
    auto source = make_string(memory, "abcdef", 6);
    auto accept = make_string(memory, "xzde", 4);
    auto absent = make_string(memory, "xyz", 3);
    auto found = string_strpbrk(memory, source, accept);
    ASSERT_TRUE(found) << found.error.message;
    auto expected = memory.advance(source, 3);
    ASSERT_TRUE(expected);
    EXPECT_EQ(found->allocation, expected->allocation);
    EXPECT_EQ(found->offset, expected->offset);
    auto not_found = string_strpbrk(memory, source, absent);
    ASSERT_TRUE(not_found) << not_found.error.message;
    EXPECT_EQ(not_found->allocation, lowir::kNoId);
}

TEST(StringSearchUnit, ConcatenationPreservesTerminatorAndHonorsCount) {
    Memory memory;
    auto storage = memory.allocate(8);
    ASSERT_TRUE(storage);
    const std::uint8_t prefix[] = {'a', 'b', 0};
    ASSERT_TRUE(memory.write_bytes(*storage, prefix));
    const auto destination = *storage;
    auto source = make_string(memory, "cdef", 4);
    auto result = string_strncat(memory, destination, source, 2);
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(read_string(memory, destination), "abcd");

    auto second = make_string(memory, "xy", 2);
    auto appended = string_strcat(memory, destination, second);
    ASSERT_TRUE(appended) << appended.error.message;
    EXPECT_EQ(read_string(memory, destination), "abcdxy");
}

TEST(StringSearchUnit, ZeroCountDoesNotReadSource) {
    Memory memory;
    auto destination = make_string(memory, "ok", 2);
    Address invalid{};
    auto result = string_strncat(memory, destination, invalid, 0);
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(read_string(memory, destination), "ok");
}

TEST(StringSearchUnit, ConcatenationBoundsFailureLeavesDestinationUntouched) {
    Memory memory({8, 16});
    auto destination = make_string(memory, "abc", 3);
    auto source = make_string(memory, "de", 2);
    ASSERT_EQ(read_string(memory, destination), "abc");
    auto result = string_strcat(memory, destination, source);
    EXPECT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::bounds);
    EXPECT_EQ(read_string(memory, destination), "abc");
}

TEST(StringSearchUnit, PropagatesTypedMemoryErrors) {
    Memory memory;
    Address invalid{};
    auto result = string_strspn(memory, invalid, invalid);
    EXPECT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::invalid_address);
}

} // namespace
} } // namespace cxc::interpret
