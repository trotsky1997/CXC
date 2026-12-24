// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include "global_memory.hpp"
namespace cxc::interpret {
using namespace test;
TEST(InterpreterGlobals, TypedZeroAndConstantDefinitionsOwnSeparateObjects) {
    Parsed input("global @zero : i32 = zero\nglobal @value : i32 = 37\n");
    ASSERT_TRUE(input.read) << input.error;
    Memory memory;
    Address saved;
    {
        auto globals = Globals::create(input.program, memory);
        ASSERT_TRUE(globals) << globals.error.message;
        auto zero = globals->address(0);
        auto value = globals->address(1);
        ASSERT_TRUE(zero);
        ASSERT_TRUE(value);
        EXPECT_NE(zero->allocation, value->allocation);
        auto zero_value = memory.load(*zero, K::I32);
        auto constant = memory.load(*value, K::I32);
        ASSERT_TRUE(zero_value);
        ASSERT_TRUE(constant);
        EXPECT_EQ(signed_value(*zero_value), 0);
        EXPECT_EQ(signed_value(*constant), 37);
        EXPECT_EQ(memory.live_bytes(), 8u);
        saved = *value;
    }
    EXPECT_EQ(memory.live_bytes(), 0u);
    EXPECT_FALSE(memory.load(saved, K::I32));
}
TEST(InterpreterGlobals, ExternalDeclarationsDoNotReceiveInventedStorage) {
    Parsed input("declare global @external : i32\n");
    ASSERT_TRUE(input.read) << input.error;
    Memory memory;
    auto globals = Globals::create(input.program, memory);
    ASSERT_TRUE(globals);
    auto external = globals->address(0);
    EXPECT_FALSE(external);
    EXPECT_EQ(external.error.code, ErrorCode::missing_symbol);
    EXPECT_EQ(memory.live_bytes(), 0u);
}
}

