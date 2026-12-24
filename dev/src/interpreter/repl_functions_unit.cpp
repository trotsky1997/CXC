// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
namespace cxc::interpret {
using namespace test;
TEST(InterpreterReplFunctions, TypedParameterAndReturnExpressionAreStored) {
    auto tokens = lex_repl("long long twice(int value) { return value * 2; }");
    ASSERT_TRUE(tokens);
    auto function = parse_repl_function(*tokens);
    ASSERT_TRUE(function) << function.error.message;
    EXPECT_EQ(function->name, "twice");
    EXPECT_EQ(function->result, K::I64);
    ASSERT_EQ(function->parameters.size(), 1u);
    EXPECT_EQ(function->parameters.front().type, K::I32);
    EXPECT_FALSE(function->expression.empty());
}
TEST(InterpreterReplFunctions, DuplicateParametersAndUnsupportedStorageAreRejected) {
    auto duplicate = lex_repl("int bad(int x, int x) { return x; }");
    ASSERT_TRUE(duplicate);
    auto rejected = parse_repl_function(*duplicate);
    EXPECT_FALSE(rejected);
    EXPECT_EQ(rejected.error.code, ErrorCode::syntax);
    auto statements = lex_repl("int bad(int x) { static int y = x; return y; }");
    ASSERT_TRUE(statements);
    EXPECT_FALSE(parse_repl_function(*statements));
}
}

