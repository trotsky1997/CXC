#include "integer_sort_calls.hpp"

#include <gtest/gtest.h>

namespace cxc { namespace interpret {

TEST(IntegerSortCalls, SortsSigned32AndSearches) {
    Memory memory;
    auto address = memory.allocate(12);
    ASSERT_TRUE(address);
    ASSERT_TRUE(memory.store(*memory.advance(*address, 0), *make_integer(lowir::TypeKind::I32, 7)));
    ASSERT_TRUE(memory.store(*memory.advance(*address, 4), *make_integer(lowir::TypeKind::I32, 0xffffffffu)));
    ASSERT_TRUE(memory.store(*memory.advance(*address, 8), *make_integer(lowir::TypeKind::I32, 2)));
    ASSERT_TRUE(cx_sort_i32(memory, *address, 3));
    EXPECT_EQ(signed_value(*memory.load(*address, lowir::TypeKind::I32)), -1);
    EXPECT_EQ(*cx_bsearch_i32(memory, *address, 3, *make_integer(lowir::TypeKind::I32, 2)), 2);
}

TEST(IntegerSortCalls, SortsUnsigned64) {
    Memory memory;
    auto address = memory.allocate(16);
    ASSERT_TRUE(address);
    ASSERT_TRUE(memory.store(*memory.advance(*address, 0), *make_integer(lowir::TypeKind::I64, 9)));
    ASSERT_TRUE(memory.store(*memory.advance(*address, 8), *make_integer(lowir::TypeKind::I64, 3)));
    ASSERT_TRUE(cx_sort_u64(memory, *address, 2));
    EXPECT_EQ(memory.load(*address, lowir::TypeKind::I64)->bits, 3u);
}

TEST(IntegerSortCalls, EmptyAndTypeMismatch) {
    Memory memory;
    EXPECT_TRUE(cx_sort_i32(memory, Address{}, 0));
    auto address = memory.allocate(4);
    ASSERT_TRUE(address);
    auto key = make_integer(lowir::TypeKind::U32, 1);
    ASSERT_TRUE(key);
    EXPECT_FALSE(cx_bsearch_i32(memory, *address, 1, *key));
}

} } // namespace cxc::interpret
