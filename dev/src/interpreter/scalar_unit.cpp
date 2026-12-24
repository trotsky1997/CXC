// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include <cmath>
namespace cxc::interpret {
using namespace test;
TEST(InterpreterScalar, NarrowingAndSignExtensionUseDeclaredKind) {
    auto small = make_integer(K::I8, 0x1ff);
    ASSERT_TRUE(small) << small.error.message;
    EXPECT_EQ(small->bits, 0xffu);
    EXPECT_EQ(signed_value(*small), -1);
    auto positive = make_integer(K::U8, 0xff);
    ASSERT_TRUE(positive);
    EXPECT_EQ(signed_value(*positive), 255);
    EXPECT_TRUE(truth(*positive));
    EXPECT_FALSE(truth(integer(K::I64, 0)));
}
TEST(InterpreterScalar, FloatingPayloadRoundTripsAndUnsupportedKindsAreExplicit) {
    auto value = make_float(K::F64, -0.0);
    ASSERT_TRUE(value);
    EXPECT_EQ(float_value(*value), 0.0);
    EXPECT_TRUE(std::signbit(float_value(*value)));
    EXPECT_FALSE(truth(*value));
    auto wide = make_float(K::F80, 1.0);
    EXPECT_FALSE(wide);
    EXPECT_EQ(wide.error.code, ErrorCode::type);
    EXPECT_FALSE(make_integer(K::I128, 42));
}
TEST(InterpreterScalar, MixedKindsCannotSilentlyReinterpretBits) {
    auto result = binary(lowir::BinaryOp::Add, integer(K::I32, 1), integer(K::I64, 1));
    EXPECT_FALSE(result);
    EXPECT_EQ(result.error.code, ErrorCode::type);
}
}

