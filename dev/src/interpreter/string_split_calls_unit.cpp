#include "string_split_calls.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace interpret {
namespace {

Address make_string(Memory& memory, const std::string& text) {
    auto allocation = memory.allocate(text.size() + 1);
    EXPECT_TRUE(allocation);
    std::vector<std::uint8_t> bytes(text.begin(), text.end());
    bytes.push_back(0);
    auto written = memory.write_bytes(allocation.value(), bytes);
    EXPECT_TRUE(written);
    return allocation.value();
}

Address make_pointer_cell(Memory& memory, Address initial = Address{}) {
    auto cell = memory.allocate(memory.pointer_width());
    EXPECT_TRUE(cell);
    auto written = memory.store_pointer(cell.value(), initial);
    EXPECT_TRUE(written);
    return cell.value();
}

std::string read_string(Memory& memory, Address address) {
    std::string result;
    for (std::size_t i = 0; i < memory.byte_limit(); ++i) {
        auto at = memory.advance(address, static_cast<std::int64_t>(i));
        ASSERT_TRUE(at);
        auto byte = memory.load(at.value(), lowir::TypeKind::U8);
        ASSERT_TRUE(byte);
        const auto value = static_cast<std::uint8_t>(byte.value().bits & 0xffu);
        if (value == 0) return result;
        result.push_back(static_cast<char>(value));
    }
    ADD_FAILURE() << "string was not terminated within Memory bounds";
    return result;
}

} // namespace

TEST(StringSplitCallsTest, StrtokRSkipsDelimitersAndKeepsIndependentCursors) {
    Memory memory;
    Address text = make_string(memory, ",,one,,two,");
    Address delimiters = make_string(memory, ",");
    Address first_save = make_pointer_cell(memory);
    Address second_save = make_pointer_cell(memory);

    auto first = string_strtok_r(memory, text, delimiters, first_save);
    ASSERT_TRUE(first);
    EXPECT_EQ(read_string(memory, first.value()), "one");
    auto independent = string_strtok_r(memory, make_string(memory, "alpha,beta"),
                                       delimiters, second_save);
    ASSERT_TRUE(independent);
    EXPECT_EQ(read_string(memory, independent.value()), "alpha");
    auto second = string_strtok_r(memory, Address{}, delimiters, first_save);
    ASSERT_TRUE(second);
    EXPECT_EQ(read_string(memory, second.value()), "two");
    auto exhausted = string_strtok_r(memory, Address{}, delimiters, first_save);
    ASSERT_TRUE(exhausted);
    EXPECT_EQ(exhausted.value().allocation, lowir::kNoId);
}

TEST(StringSplitCallsTest, StrtokRDelimiterOnlyAndEmptyDelimiterSet) {
    Memory memory;
    Address delimiters = make_string(memory, ":");
    Address save = make_pointer_cell(memory);
    auto empty = string_strtok_r(memory, make_string(memory, ":::"), delimiters, save);
    ASSERT_TRUE(empty);
    EXPECT_EQ(empty.value().allocation, lowir::kNoId);

    Address no_delimiters = make_string(memory, "");
    auto whole = string_strtok_r(memory, make_string(memory, "abc"), no_delimiters, save);
    ASSERT_TRUE(whole);
    EXPECT_EQ(read_string(memory, whole.value()), "abc");
}

TEST(StringSplitCallsTest, StrsepReturnsLeadingAdjacentAndTrailingEmptyTokens) {
    Memory memory;
    Address text = make_string(memory, ",a,,b,");
    Address stringp = make_pointer_cell(memory, text);
    Address delimiters = make_string(memory, ",");

    const std::vector<std::string> expected{"", "a", "", "b", ""};
    for (const auto& item : expected) {
        auto token = string_strsep(memory, stringp, delimiters);
        ASSERT_TRUE(token);
        ASSERT_NE(token.value().allocation, lowir::kNoId);
        EXPECT_EQ(read_string(memory, token.value()), item);
    }
    auto done = string_strsep(memory, stringp, delimiters);
    ASSERT_TRUE(done);
    EXPECT_EQ(done.value().allocation, lowir::kNoId);
}

TEST(StringSplitCallsTest, StrsepWithNoDelimitersReturnsWholeStringOnce) {
    Memory memory;
    Address text = make_string(memory, "whole");
    Address stringp = make_pointer_cell(memory, text);
    Address delimiters = make_string(memory, "");

    auto token = string_strsep(memory, stringp, delimiters);
    ASSERT_TRUE(token);
    EXPECT_EQ(read_string(memory, token.value()), "whole");
    auto done = string_strsep(memory, stringp, delimiters);
    ASSERT_TRUE(done);
    EXPECT_EQ(done.value().allocation, lowir::kNoId);
}

TEST(StringSplitCallsTest, DelimiterNulIsNeverMatchedAndTokenEndNulIsPreserved) {
    Memory memory;
    Address text = make_string(memory, "x\0y");
    Address delimiters = make_string(memory, "\0");
    Address save = make_pointer_cell(memory);

    auto token = string_strtok_r(memory, text, delimiters, save);
    ASSERT_TRUE(token);
    EXPECT_EQ(read_string(memory, token.value()), "x");
    auto end = string_strtok_r(memory, Address{}, delimiters, save);
    ASSERT_TRUE(end);
    EXPECT_EQ(end.value().allocation, lowir::kNoId);
}

} } // namespace cxc::interpret
