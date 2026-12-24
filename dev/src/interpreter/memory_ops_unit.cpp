// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include "memory_ops.hpp"
namespace cxc::interpret {
using namespace test;
TEST(InterpreterMemoryOps, StringCopyAndMoveUseInterpreterObjects) {
    Memory memory;
    auto object = memory.allocate(16);
    ASSERT_TRUE(object);
    auto at = [&](std::size_t offset) { return Address{object->allocation, object->generation, offset}; };
    ASSERT_TRUE(memory.store(at(0), integer(K::U8, 'a')));
    ASSERT_TRUE(memory.store(at(1), integer(K::U8, 'b')));
    ASSERT_TRUE(memory.store(at(2), integer(K::U8, 'c')));
    ASSERT_TRUE(memory.store(at(3), integer(K::U8, 0)));
    auto length = memory_strlen(memory, *object, 4);
    ASSERT_TRUE(length);
    EXPECT_EQ(*length, 3u);
    auto short_cap = memory_strlen(memory, *object, 3);
    EXPECT_FALSE(short_cap);
    EXPECT_EQ(short_cap.error.code, ErrorCode::limit);
    ASSERT_TRUE(memory_copy(memory, at(4), *object, 4));
    auto equal = memory_compare(memory, at(4), *object, 4);
    ASSERT_TRUE(equal);
    EXPECT_EQ(*equal, 0);
    ASSERT_TRUE(memory_move(memory, at(5), at(4), 3));
    EXPECT_EQ(memory.load(at(5), K::U8)->bits, static_cast<unsigned>('a'));
    EXPECT_EQ(memory.load(at(6), K::U8)->bits, static_cast<unsigned>('b'));
    EXPECT_EQ(memory.load(at(7), K::U8)->bits, static_cast<unsigned>('c'));
    ASSERT_TRUE(memory_fill(memory, at(12), 0x5a, 2));
    EXPECT_EQ(memory.load(at(13), K::U8)->bits, 0x5au);
}
TEST(InterpreterMemoryOps, BoundsAndUninitializedReadsReturnErrors) {
    Memory memory;
    auto source = memory.allocate(4);
    auto destination = memory.allocate(4);
    ASSERT_TRUE(source);
    ASSERT_TRUE(destination);
    auto missing = memory_copy(memory, *destination, *source, 4);
    EXPECT_FALSE(missing);
    EXPECT_EQ(missing.error.code, ErrorCode::uninitialized);
    ASSERT_TRUE(memory_fill(memory, *source, 1, 4));
    auto outside = memory_copy(memory, *destination, *source, 5);
    EXPECT_FALSE(outside);
    EXPECT_EQ(outside.error.code, ErrorCode::bounds);
    EXPECT_TRUE(memory_copy(memory, {}, {}, 0));
}
}

