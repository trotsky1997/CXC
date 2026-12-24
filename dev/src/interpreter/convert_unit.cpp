// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include <limits>
namespace cxc::interpret {
using namespace test;
TEST(InterpreterConvert, SignAndZeroExtensionHaveDistinctValues) {
    auto sign = convert(lowir::ConvertOp::SExt, integer(K::I8, 0xff), K::I64);
    auto zero = convert(lowir::ConvertOp::ZExt, integer(K::U8, 0xff), K::I64);
    ASSERT_TRUE(sign);
    ASSERT_TRUE(zero);
    EXPECT_EQ(signed_value(*sign), -1);
    EXPECT_EQ(signed_value(*zero), 255);
}
TEST(InterpreterConvert, FloatingConversionChecksRangeBeforeHostCast) {
    auto valid = convert(lowir::ConvertOp::FPToSI, floating(K::F64, -2.75), K::I32);
    ASSERT_TRUE(valid);
    EXPECT_EQ(signed_value(*valid), -2);
    auto infinite = convert(lowir::ConvertOp::FPToSI, floating(K::F64, std::numeric_limits<double>::infinity()), K::I32);
    EXPECT_FALSE(infinite);
    EXPECT_EQ(infinite.error.code, ErrorCode::overflow);
    auto unsigned_negative = convert(lowir::ConvertOp::FPToUI, floating(K::F64, -1), K::U32);
    EXPECT_FALSE(unsigned_negative);
    EXPECT_EQ(unsigned_negative.error.code, ErrorCode::overflow);
}
TEST(InterpreterConvert, TruncationAndFloatingWideningUseActualTargetKinds) {
    auto narrow = convert(lowir::ConvertOp::Trunc, integer(K::I64, 0x1234), K::U8);
    ASSERT_TRUE(narrow);
    EXPECT_EQ(narrow->bits, 0x34u);
    auto widened = convert(lowir::ConvertOp::FPExt, floating(K::F32, 0.5), K::F64);
    ASSERT_TRUE(widened);
    EXPECT_EQ(float_value(*widened), 0.5);
}
}

