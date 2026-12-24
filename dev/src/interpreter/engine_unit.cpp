// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
namespace cxc::interpret {
using namespace test;
TEST(InterpreterEngine, RealParsedProgramCallsAndReturnsFortyTwo) {
    Parsed input(
        "function @inc(%a : i64) -> i64 {\nblock ^entry:\n"
        "%v = binary add i64 %a, 1\nreturn i64 %v\n}\n"
        "function @main() -> i64 {\nblock ^entry:\n"
        "%v = call i64 @inc(41)\nreturn i64 %v\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto execution = Engine(input.program).run("main");
    ASSERT_TRUE(execution) << execution.error.message;
    ASSERT_NE(scalar(execution), nullptr);
    EXPECT_EQ(signed_value(*scalar(execution)), 42);
    EXPECT_GT(execution->instructions, 0u);
}
TEST(InterpreterEngine, LoopPhiReadsPredecessorValues) {
    Parsed input(
        "function @sum(%n : i64) -> i64 {\n"
        "block ^entry:\njump ^loop\n"
        "block ^loop:\n%i = phi i64 [^entry: 0, ^body: %next]\n"
        "%s = phi i64 [^entry: 0, ^body: %sum]\n"
        "%done = compare ge i64 %i, %n\nbranch %done, ^exit, ^body\n"
        "block ^body:\n%sum = binary add i64 %s, %i\n"
        "%next = binary add i64 %i, 1\njump ^loop\n"
        "block ^exit:\nreturn i64 %s\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto execution = Engine(input.program).run("sum", {integer(K::I64, 5)});
    ASSERT_TRUE(execution) << execution.error.message;
    ASSERT_NE(scalar(execution), nullptr);
    EXPECT_EQ(signed_value(*scalar(execution)), 10);
}
TEST(InterpreterEngine, InstructionAndCancellationLimitsIdentifyFailingInstruction) {
    Parsed input("function @spin() -> i64 {\nblock ^entry:\njump ^entry\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    Limits limits;
    limits.max_steps = 3;
    auto exhausted = Engine(input.program, limits).run("spin");
    ASSERT_FALSE(exhausted);
    EXPECT_EQ(exhausted.error.code, ErrorCode::limit);
    EXPECT_NE(exhausted.error.symbol, lowir::kNoId);
    EXPECT_NE(exhausted.error.instruction, lowir::kNoId);
    unsigned polls = 0;
    auto cancelled = Engine(input.program, {}, [&] { return ++polls == 2; }).run("spin");
    ASSERT_FALSE(cancelled);
    EXPECT_EQ(cancelled.error.code, ErrorCode::cancelled);
}
TEST(InterpreterEngine, MissingEntryAndZeroDivisionAreTypedErrors) {
    Parsed input("function @divide() -> i64 {\nblock ^entry:\n%v = binary div i64 7, 0\nreturn i64 %v\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto absent = Engine(input.program).run("missing");
    ASSERT_FALSE(absent);
    EXPECT_EQ(absent.error.code, ErrorCode::missing_symbol);
    auto zero = Engine(input.program).run("divide");
    ASSERT_FALSE(zero);
    EXPECT_EQ(zero.error.code, ErrorCode::division_by_zero);
    EXPECT_NE(zero.error.instruction, lowir::kNoId);
}
TEST(InterpreterEngine, ActualExternalCharacterFunctions) {
    Parsed input(
        "declare function @toupper(%c : i32) -> i32\n"
        "declare function @isalpha(%c : i32) -> i32\n"
        "function @entry() -> i32 {\nblock ^entry:\n"
        "%upper = call i32 @toupper(97)\n"
        "%alpha = call i32 @isalpha(%upper)\n"
        "%sum = binary add i32 %upper, %alpha\nreturn i32 %sum\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto result = Engine(input.program).run("entry");
    ASSERT_TRUE(result) << result.error.message;
    ASSERT_NE(scalar(result), nullptr);
    EXPECT_EQ(signed_value(*scalar(result)), 66);
}
TEST(InterpreterEngine, ActualExternalIntegerAbs) {
    Parsed input("declare function @abs(%value : i32) -> i32\n"
                 "function @main() -> i32 {\nblock ^entry:\n"
                 "%result = call i32 @abs(-27)\nreturn i32 %result\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto result=Engine(input.program).run("main");
    ASSERT_TRUE(result) << result.error.message;
    ASSERT_NE(scalar(result),nullptr);
    EXPECT_EQ(signed_value(*scalar(result)),27);
}
}
