#include "wide_string_calls.hpp"
#include <gtest/gtest.h>
#include <array>

using namespace cxc::interpret;
TEST(WideStringCalls, SymbolicUtf16AndUtf32) {
    Memory memory;
    auto text=memory.allocate(6),copy=memory.allocate(6);
    ASSERT_TRUE(text && copy);
    constexpr std::array<std::uint8_t,6> data{0x41,0,0x2d,0x4e,0,0};
    ASSERT_TRUE(memory.write_bytes(*text,data));
    EXPECT_EQ(*wide_length(memory,*text,2),2u);
    auto found=wide_find(memory,*text,0x4e2d,2);
    ASSERT_TRUE(found); EXPECT_EQ(found->offset,2);
    ASSERT_TRUE(wide_copy(memory,*copy,*text,2));
    EXPECT_EQ(*wide_compare(memory,*text,*copy,2),0);
    auto missing=wide_find(memory,*text,0x42,2);
    ASSERT_TRUE(missing); EXPECT_EQ(missing->allocation,lowir::kNoId);
    auto wide=memory.allocate(8); ASSERT_TRUE(wide);
    constexpr std::array<std::uint8_t,8> data32{0x42,0xf6,1,0,0,0,0,0};
    ASSERT_TRUE(memory.write_bytes(*wide,data32));
    EXPECT_EQ(*wide_length(memory,*wide,4),1u);
    EXPECT_FALSE(wide_copy(memory,*text,*wide,4));
}

