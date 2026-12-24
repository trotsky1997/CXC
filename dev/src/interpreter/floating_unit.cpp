// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include <cmath>
#include <limits>
namespace cxc::interpret {
using namespace test;
TEST(InterpreterFloating, F32RoundsAtEachOperationBoundary) {
    auto sum = floating_binary(lowir::BinaryOp::Add, floating(K::F32, 16777216.0), floating(K::F32, 1.0));
    ASSERT_TRUE(sum);
    EXPECT_EQ(sum->kind, K::F32);
    EXPECT_EQ(float_value(*sum), 16777216.0);
}
TEST(InterpreterFloating, NaNAndInfinityRemainFloatingValues) {
    auto infinity = floating_binary(lowir::BinaryOp::Div, floating(K::F64, 1), floating(K::F64, 0));
    ASSERT_TRUE(infinity);
    EXPECT_TRUE(std::isinf(float_value(*infinity)));
    auto nan = floating(K::F64, std::numeric_limits<double>::quiet_NaN());
    auto equal = floating_compare(lowir::ComparePredicate::Eq, nan, nan);
    auto different = floating_compare(lowir::ComparePredicate::Ne, nan, nan);
    ASSERT_TRUE(equal);
    ASSERT_TRUE(different);
    EXPECT_FALSE(truth(*equal));
    EXPECT_TRUE(truth(*different));
}
TEST(InterpreterFloating, NegationPreservesSignedZeroAndRejectsBitOperations) {
    auto negated = floating_unary(lowir::UnaryOp::Neg, floating(K::F64, 0));
    ASSERT_TRUE(negated);
    EXPECT_TRUE(std::signbit(float_value(*negated)));
    auto invalid = floating_binary(lowir::BinaryOp::And, floating(K::F64, 1), floating(K::F64, 2));
    EXPECT_FALSE(invalid);
    EXPECT_EQ(invalid.error.code, ErrorCode::unsupported);
}
}

