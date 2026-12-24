// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include "exception_state.hpp"

namespace cxc::interpret {
using namespace test;
TEST(InterpreterExceptionRegions, TryReadRetiresButCleanupReadStaysUntilEnd) {
    ExceptionRegions regions;
    regions.push(10, false);
    regions.push(20, true);
    ASSERT_EQ(regions.dispatch(), 20u);
    regions.exception_read();
    ASSERT_TRUE(regions.end());
    ASSERT_EQ(regions.dispatch(), 10u);
    regions.exception_read();
    EXPECT_FALSE(regions.dispatch());
    EXPECT_FALSE(regions.end());
}
TEST(InterpreterExceptionRegions, BareCleanupRetainsLandingAndResumeSkipsActiveRecords) {
    ExceptionRegions regions;
    regions.push(1, false);
    regions.push(2, false);
    ASSERT_EQ(regions.dispatch(), 2u);
    regions.cleanup_clause();
    regions.exception_read();
    EXPECT_EQ(regions.dispatch(), 1u);
    EXPECT_FALSE(regions.dispatch());
}
TEST(InterpreterExceptionStorage, RethrowKeepsPayloadUntilLastMatchingCatchEnds) {
    Memory memory;
    ExceptionStorage storage(memory);
    auto payload = storage.allocate(4);
    ASSERT_TRUE(payload);
    ASSERT_TRUE(memory.store(*payload, integer(K::I32, 42)));
    ASSERT_TRUE(storage.start(*payload, 7, 9));
    auto first = storage.begin_catch(*payload);
    ASSERT_TRUE(first);
    EXPECT_FALSE(storage.pending());
    ASSERT_TRUE(storage.rethrow());
    auto ended = storage.end_catch();
    ASSERT_TRUE(ended);
    EXPECT_FALSE(*ended);
    ASSERT_TRUE(memory.load(*payload, K::I32));
    auto second = storage.begin_catch(*payload);
    ASSERT_TRUE(second);
    EXPECT_EQ((*second)->type, 7u);
    auto finished = storage.end_catch();
    ASSERT_TRUE(finished);
    ASSERT_TRUE(*finished);
    storage.release(*finished);
    EXPECT_FALSE(memory.load(*payload, K::I32));
    EXPECT_EQ(memory.live_bytes(), 0u);
    EXPECT_FALSE(storage.resume(*first));
}
TEST(InterpreterExceptionStorage, NestedDifferentExceptionDoesNotConsumeOuterCatch) {
    Memory memory;
    ExceptionStorage storage(memory);
    auto outer = storage.allocate(4), inner = storage.allocate(8);
    ASSERT_TRUE(outer); ASSERT_TRUE(inner);
    ASSERT_TRUE(storage.start(*outer, 1, lowir::kNoId));
    ASSERT_TRUE(storage.begin_catch(*outer));
    ASSERT_TRUE(storage.start(*inner, 2, lowir::kNoId));
    ASSERT_TRUE(storage.begin_catch(*inner));
    auto end_inner = storage.end_catch();
    ASSERT_TRUE(end_inner); ASSERT_TRUE(*end_inner);
    storage.release(*end_inner);
    ASSERT_TRUE(storage.rethrow());
    ASSERT_TRUE(storage.pending());
    EXPECT_EQ(storage.pending()->type, 1u);
    auto end_outer = storage.end_catch();
    ASSERT_TRUE(end_outer); EXPECT_FALSE(*end_outer);
    storage.clear();
    EXPECT_EQ(memory.live_bytes(), 0u);
}
TEST(InterpreterExceptionStorage, UnthrownAllocationBudgetAndMalformedCatchAreExplicit) {
    Memory memory({4, 2});
    ExceptionStorage storage(memory);
    auto payload = storage.allocate(4);
    ASSERT_TRUE(payload);
    EXPECT_FALSE(storage.allocate(1));
    EXPECT_FALSE(storage.begin_catch(*payload));
    EXPECT_FALSE(storage.end_catch());
    auto no_catch = storage.rethrow();
    ASSERT_FALSE(no_catch);
    EXPECT_EQ(no_catch.error.code, ErrorCode::terminated);
    ASSERT_TRUE(storage.free_unthrown(*payload));
    EXPECT_FALSE(storage.free_unthrown(*payload));
    EXPECT_EQ(memory.live_bytes(), 0u);
}
} // namespace cxc::interpret
