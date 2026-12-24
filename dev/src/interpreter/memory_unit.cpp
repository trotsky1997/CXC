// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
namespace cxc::interpret {
using namespace test;
TEST(InterpreterMemory, InitializationAndByteBoundsApplyToEveryScalarAccess) {
    Memory memory;
    auto base = memory.allocate(8);
    ASSERT_TRUE(base);
    auto missing = memory.load(*base, K::I32);
    EXPECT_FALSE(missing);
    EXPECT_EQ(missing.error.code, ErrorCode::uninitialized);
    ASSERT_TRUE(memory.store(*base, integer(K::I32, 42)));
    auto value = memory.load(*base, K::I32);
    ASSERT_TRUE(value);
    EXPECT_EQ(signed_value(*value), 42);
    auto tail = memory.advance(*base, 7);
    ASSERT_TRUE(tail);
    auto outside = memory.load(*tail, K::I32);
    EXPECT_FALSE(outside);
    EXPECT_EQ(outside.error.code, ErrorCode::bounds);
    auto still_missing = memory.advance(*base, 4);
    ASSERT_TRUE(still_missing);
    EXPECT_FALSE(memory.load(*still_missing, K::I32));
    ASSERT_TRUE(memory.zero(*still_missing, 4));
    EXPECT_EQ(memory.load(*still_missing, K::I32)->bits, 0u);
}
TEST(InterpreterMemory, ReleasedGenerationCannotAccessReusedObject) {
    Memory memory({8, 1});
    auto before = memory.allocate(8);
    ASSERT_TRUE(before);
    ASSERT_TRUE(memory.release(*before));
    auto after = memory.allocate(8);
    ASSERT_TRUE(after);
    EXPECT_EQ(after->allocation, before->allocation);
    EXPECT_NE(after->generation, before->generation);
    auto stale = memory.load(*before, K::I8);
    EXPECT_FALSE(stale);
    EXPECT_EQ(stale.error.code, ErrorCode::invalid_address);
    EXPECT_EQ(memory.live_bytes(), 8u);
}
TEST(InterpreterMemory, ByteAndObjectBudgetsRejectAdditionalStorage) {
    Memory memory({4, 1});
    EXPECT_FALSE(memory.allocate(5));
    auto base = memory.allocate(4);
    ASSERT_TRUE(base);
    auto exhausted = memory.allocate(0);
    EXPECT_FALSE(exhausted);
    EXPECT_EQ(exhausted.error.code, ErrorCode::limit);
    EXPECT_FALSE(memory.advance(*base, -1));
    EXPECT_FALSE(memory.advance(*base, 5));
}
}

