// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include <limits>
namespace cxc::interpret {
using namespace test;
TEST(InterpreterInteger, WidthWrapAndSignedDivisionAreTargetScalarOperations) {
    auto wrap = integer_binary(lowir::BinaryOp::Add, integer(K::U8, 255), integer(K::U8, 2));
    ASSERT_TRUE(wrap);
    EXPECT_EQ(wrap->bits, 1u);
    auto quotient = integer_binary(lowir::BinaryOp::Div, integer(K::I64, -7), integer(K::I64, 3));
    ASSERT_TRUE(quotient);
    EXPECT_EQ(signed_value(*quotient), -2);
    auto remainder = integer_binary(lowir::BinaryOp::Mod, integer(K::I64, -7), integer(K::I64, 3));
    ASSERT_TRUE(remainder);
    EXPECT_EQ(signed_value(*remainder), -1);
}
TEST(InterpreterInteger, DivisionAndShiftErrorsAreTyped) {
    auto zero = integer_binary(lowir::BinaryOp::UDiv, integer(K::U32, 9), integer(K::U32, 0));
    EXPECT_FALSE(zero);
    EXPECT_EQ(zero.error.code, ErrorCode::division_by_zero);
    auto overflow = integer_binary(lowir::BinaryOp::Div, integer(K::I64, std::uint64_t(1)<<63), integer(K::I64, -1));
    EXPECT_FALSE(overflow);
    EXPECT_EQ(overflow.error.code, ErrorCode::overflow);
    auto shift = integer_binary(lowir::BinaryOp::Shl, integer(K::I32, 1), integer(K::I32, 32));
    EXPECT_FALSE(shift);
    EXPECT_EQ(shift.error.code, ErrorCode::bounds);
}
TEST(InterpreterInteger, SignedAndUnsignedComparisonsRemainDifferent) {
    auto less = integer_compare(lowir::ComparePredicate::Lt, integer(K::I64, -1), integer(K::I64, 1));
    auto unsigned_less = integer_compare(lowir::ComparePredicate::Ult, integer(K::I64, -1), integer(K::I64, 1));
    ASSERT_TRUE(less);
    ASSERT_TRUE(unsigned_less);
    EXPECT_TRUE(truth(*less));
    EXPECT_FALSE(truth(*unsigned_less));
}
}

