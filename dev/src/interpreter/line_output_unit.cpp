#include "line_output.hpp"
#include <gtest/gtest.h>
#include <array>
#include <vector>

using namespace cxc::interpret;
TEST(LineOutput, ExplicitCountRetainsEmbeddedNul) {
    Memory memory;
    auto buffer=memory.allocate(3);
    ASSERT_TRUE(buffer);
    constexpr std::array<std::uint8_t,3> bytes{'a',0,'b'};
    ASSERT_TRUE(memory.write_bytes(*buffer,bytes));
    std::vector<std::uint8_t> output;
    auto emit=[&](std::uint8_t b){output.push_back(b);return Result<bool>::success(true);};
    auto count=write_local_bytes(memory,*buffer,3,emit);
    ASSERT_TRUE(count); EXPECT_EQ(*count,3u);
    EXPECT_EQ(output,(std::vector<std::uint8_t>{'a',0,'b'}));
    output.clear();
    auto text=write_local_bytes(memory,*buffer,std::nullopt,emit);
    ASSERT_TRUE(text); EXPECT_EQ(*text,1u);
    EXPECT_EQ(output,(std::vector<std::uint8_t>{'a'}));
}

