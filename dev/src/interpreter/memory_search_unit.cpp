#include "memory_search.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <limits>
#include <span>

namespace cxc { namespace interpret {
namespace {

void expect_address(Address actual, Address expected) {
    EXPECT_EQ(actual.allocation, expected.allocation);
    EXPECT_EQ(actual.generation, expected.generation);
    EXPECT_EQ(actual.offset, expected.offset);
}

class MemorySearchTest : public ::testing::Test {
protected:
    Memory memory;

    template<std::size_t N>
    Address make_bytes(const std::array<std::uint8_t, N>& bytes) {
        auto allocation = memory.allocate(N);
        if (!allocation) {
            ADD_FAILURE() << allocation.error.message;
            return {};
        }
        auto written = memory.write_bytes(*allocation, std::span<const std::uint8_t>(bytes));
        if (!written) ADD_FAILURE() << written.error.message;
        return *allocation;
    }
};

TEST_F(MemorySearchTest, CharacterSearchReturnsFirstAndLastSymbolicAddresses) {
    auto base = make_bytes(std::array<std::uint8_t, 6>{0, 255, 7, 255, 0, 255});
    auto first = memory_memchr(memory, base, 255, 6);
    ASSERT_TRUE(first) << first.error.message;
    expect_address(*first, Address{base.allocation, base.generation, 1});
    auto last = memory_memrchr(memory, base, 255, 6);
    ASSERT_TRUE(last) << last.error.message;
    expect_address(*last, Address{base.allocation, base.generation, 5});
    Address slice{base.allocation, base.generation, 2};
    auto sliced = memory_memchr(memory, slice, 0, 3);
    ASSERT_TRUE(sliced);
    expect_address(*sliced, Address{base.allocation, base.generation, 4});
    auto absent = memory_memrchr(memory, slice, 7, 0);
    ASSERT_TRUE(absent);
    expect_address(*absent, Address{});
    absent = memory_memchr(memory, base, 42, 6);
    ASSERT_TRUE(absent);
    expect_address(*absent, Address{});
}

TEST_F(MemorySearchTest, EmptyOperationsDoNotReadNullAddresses) {
    auto forward = memory_memchr(memory, {}, 0, 0);
    auto reverse = memory_memrchr(memory, {}, 0, 0);
    auto copy = memory_memccpy(memory, {}, {}, 0, 0);
    ASSERT_TRUE(forward);
    ASSERT_TRUE(reverse);
    ASSERT_TRUE(copy);
    expect_address(*forward, Address{});
    expect_address(*reverse, Address{});
    expect_address(*copy, Address{});
    Address haystack{12, 4, 9};
    auto empty = memory_memmem(memory, haystack, 10, {}, 0);
    ASSERT_TRUE(empty);
    expect_address(*empty, haystack);
    auto too_long = memory_memmem(memory, {}, 1, {}, 2);
    ASSERT_TRUE(too_long);
    expect_address(*too_long, Address{});
}

TEST_F(MemorySearchTest, SubsequenceSearchHandlesRepeatedPrefixesAndBounds) {
    auto haystack = make_bytes(std::array<std::uint8_t, 7>{1, 1, 1, 2, 1, 1, 2});
    auto needle = make_bytes(std::array<std::uint8_t, 3>{1, 1, 2});
    auto found = memory_memmem(memory, haystack, 7, needle, 3);
    ASSERT_TRUE(found) << found.error.message;
    expect_address(*found, Address{haystack.allocation, haystack.generation, 1});
    auto absent = memory_memmem(memory, haystack, 3, needle, 3);
    ASSERT_TRUE(absent);
    expect_address(*absent, Address{});
    Address tail{haystack.allocation, haystack.generation, 4};
    auto at_end = memory_memmem(memory, tail, 3, needle, 3);
    ASSERT_TRUE(at_end);
    expect_address(*at_end, tail);
}

TEST_F(MemorySearchTest, CopyStopsAfterMatchAndLeavesSuffixUntouched) {
    auto source = make_bytes(std::array<std::uint8_t, 5>{8, 0, 9, 0, 7});
    auto dest = make_bytes(std::array<std::uint8_t, 6>{3, 3, 3, 3, 3, 3});
    Address start{dest.allocation, dest.generation, 1};
    auto result = memory_memccpy(memory, start, source, 0, 5);
    ASSERT_TRUE(result) << result.error.message;
    expect_address(*result, Address{dest.allocation, dest.generation, 3});
    const std::array<std::uint8_t, 6> expected{3, 8, 0, 3, 3, 3};
    for (std::size_t i = 0; i < expected.size(); ++i) {
        auto byte = memory.load(Address{dest.allocation, dest.generation, i}, lowir::TypeKind::U8);
        ASSERT_TRUE(byte);
        EXPECT_EQ(byte->bits, expected[i]);
    }
}

TEST_F(MemorySearchTest, CopyWithoutMatchCopiesCountAndReturnsNull) {
    auto source = make_bytes(std::array<std::uint8_t, 3>{4, 5, 6});
    auto dest = make_bytes(std::array<std::uint8_t, 3>{0, 0, 0});
    auto result = memory_memccpy(memory, dest, source, 99, 3);
    ASSERT_TRUE(result) << result.error.message;
    expect_address(*result, Address{});
    auto comparison = memory_memmem(memory, dest, 3, source, 3);
    ASSERT_TRUE(comparison);
    expect_address(*comparison, dest);
}

TEST_F(MemorySearchTest, CopyDoesNotReadBeyondEarlyMatch) {
    auto source = make_bytes(std::array<std::uint8_t, 2>{1, 2});
    auto dest = make_bytes(std::array<std::uint8_t, 2>{0, 0});
    auto result = memory_memccpy(memory, dest, source, 2, 100);
    ASSERT_TRUE(result) << result.error.message;
    expect_address(*result, Address{dest.allocation, dest.generation, 2});
}

TEST_F(MemorySearchTest, InvalidAndReleasedAddressesProduceTypedFailures) {
    auto allocation = memory.allocate(2);
    ASSERT_TRUE(allocation);
    auto released = memory.release(*allocation);
    ASSERT_TRUE(released);
    auto stale = memory_memchr(memory, *allocation, 1, 1);
    EXPECT_FALSE(stale);
    EXPECT_EQ(stale.error.code, ErrorCode::invalid_address);
    auto null_read = memory_memrchr(memory, {}, 1, 1);
    EXPECT_FALSE(null_read);
    EXPECT_EQ(null_read.error.code, ErrorCode::invalid_address);
}

TEST_F(MemorySearchTest, UninitializedBytesProduceTypedFailure) {
    auto allocation = memory.allocate(2);
    ASSERT_TRUE(allocation);
    auto result = memory_memchr(memory, *allocation, 0, 1);
    EXPECT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::uninitialized);
}

TEST_F(MemorySearchTest, AddressArithmeticOverflowIsReported) {
    auto base = make_bytes(std::array<std::uint8_t, 1>{0});
    base.offset = std::numeric_limits<std::size_t>::max();
    auto result = memory_memrchr(memory, base, 0, 2);
    EXPECT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::overflow);
}

} // namespace
} } // namespace cxc::interpret
