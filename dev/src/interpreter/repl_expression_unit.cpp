// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
namespace cxc::interpret {
using namespace test;
TEST(InterpreterReplExpression, PrecedenceAndShortCircuitAvoidUnselectedErrors) {
    auto value = expression("2 + 5 * 8");
    ASSERT_TRUE(value) << value.error.message;
    EXPECT_EQ(signed_value(*value), 42);
    auto conjunction = expression("false && (1 / 0)");
    auto disjunction = expression("true || missing");
    auto conditional = expression("true ? 42 : missing");
    ASSERT_TRUE(conjunction);
    ASSERT_TRUE(disjunction);
    ASSERT_TRUE(conditional);
    EXPECT_FALSE(truth(*conjunction));
    EXPECT_TRUE(truth(*disjunction));
    EXPECT_EQ(signed_value(*conditional), 42);
}
TEST(InterpreterReplExpression, BinaryAndDigitSeparatedNumericLiterals) {
    auto total = expression("1'000 + 0b10'10 + 0x2'0");
    ASSERT_TRUE(total) << total.error.message;
    EXPECT_EQ(signed_value(*total), 1042);
    auto octal = expression("0'52");
    ASSERT_TRUE(octal);
    EXPECT_EQ(signed_value(*octal), 42);
    auto fraction = expression("1.2'5e0'1");
    ASSERT_TRUE(fraction);
    EXPECT_DOUBLE_EQ(float_value(*fraction), 12.5);
}

TEST(InterpreterReplExpression, NarrowCharacterLiteralsAndEscapes) {
    const auto character = expression("'A'");
    ASSERT_TRUE(character) << character.error.message;
    EXPECT_EQ(character->kind, K::I8);
    EXPECT_EQ(signed_value(*character), 65);
    const auto escaped = expression(R"('\x2a' + '\n')");
    ASSERT_TRUE(escaped) << escaped.error.message;
    EXPECT_EQ(signed_value(*escaped), 52);
    const auto quote = expression(R"('\'')");
    ASSERT_TRUE(quote) << quote.error.message;
    EXPECT_EQ(signed_value(*quote), 39);
    for (const char* invalid : {"''", "'AB'", R"('\x100')", "U'A'"}) {
        const auto rejected = expression(invalid);
        EXPECT_FALSE(rejected) << invalid;
        EXPECT_EQ(rejected.error.code, ErrorCode::syntax);
    }
}

TEST(InterpreterReplExpression, MixedArithmeticAndInvalidSourceHaveTypedResults) {
    auto value = expression("1 + 0.5");
    ASSERT_TRUE(value) << value.error.message;
    EXPECT_EQ(value->kind, K::F64);
    EXPECT_DOUBLE_EQ(float_value(*value), 1.5);
    auto overflow = expression("2147483647 + 1");
    EXPECT_FALSE(overflow);
    EXPECT_EQ(overflow.error.code, ErrorCode::overflow);
    auto missing = expression("undefined + 1");
    EXPECT_FALSE(missing);
    EXPECT_EQ(missing.error.code, ErrorCode::missing_symbol);
    auto trailing = expression("1 2");
    EXPECT_FALSE(trailing);
    EXPECT_EQ(trailing.error.code, ErrorCode::syntax);
}
}

