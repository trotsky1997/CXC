// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include "address_cells.hpp"
namespace cxc::interpret {
TEST(InterpreterAddressCells, SymbolicPointersRetainGenerationAndExactCellWidth) {
    AddressCells cells(8);
    const Address cell{7, 3, 16}, target{11, 5, 9};
    ASSERT_TRUE(cells.store(cell, target).stored);
    auto loaded = cells.load(cell, 8);
    ASSERT_TRUE(loaded.found);
    EXPECT_EQ(loaded.value.allocation, target.allocation);
    EXPECT_EQ(loaded.value.generation, target.generation);
    EXPECT_EQ(loaded.value.offset, target.offset);
    EXPECT_FALSE(cells.load({7, 4, 16}, 8).found);
    EXPECT_FALSE(cells.load(cell, 4).found);
    EXPECT_EQ(cells.invalidate({7, 3, 23}, 1), 1u);
    EXPECT_FALSE(cells.load(cell, 8).found);
}
TEST(InterpreterAddressCells, OverlappingWritesAndReleaseRemoveOldIdentity) {
    AddressCells cells(8);
    ASSERT_TRUE(cells.store({7, 3, 16}, {}, true).stored);
    EXPECT_TRUE(cells.load({7, 3, 16}, 8).is_null);
    auto overlap = cells.store({7, 3, 23}, {8, 1, 0});
    EXPECT_TRUE(overlap.stored);
    EXPECT_TRUE(overlap.invalidated);
    EXPECT_FALSE(cells.load({7, 3, 16}, 8).found);
    EXPECT_EQ(cells.invalidate_allocation(7, 3), 1u);
    EXPECT_EQ(cells.size(), 0u);
    AddressCells disabled(0);
    EXPECT_FALSE(disabled.store({1, 1, 0}, {2, 1, 0}).stored);
}
}

