// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
namespace cxc::interpret {
using namespace test;
TEST(InterpreterEvaluate, ParsedBinaryProducesTypedScalarWithoutDefiningItImplicitly) {
    Parsed input("function @answer() -> i64 {\nblock ^entry:\n%v = binary add i64 20, 22\nreturn i64 %v\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    Memory memory;
    Frame frame(body(input.program), memory);
    ASSERT_TRUE(frame.initialize({}));
    const auto& instruction = frame.body.instructions.front();
    auto value = evaluate_instruction(frame, instruction);
    ASSERT_TRUE(value) << value.error.message;
    ASSERT_TRUE(value->has_value());
    ASSERT_TRUE(std::holds_alternative<Scalar>(**value));
    EXPECT_EQ(signed_value(std::get<Scalar>(**value)), 42);
    EXPECT_FALSE(frame.temporaries.at(instruction.result));
    ASSERT_TRUE(frame.define(instruction.result, **value));
    EXPECT_TRUE(frame.temporaries.at(instruction.result));
}
TEST(InterpreterEvaluate, StoreIsAnEffectAndLoadUsesTheSameObject) {
    Parsed input("function @local() -> i64 {\nslot $value : i64\nblock ^entry:\nstore i64 42, $value\n%v = load i64 $value\nreturn i64 %v\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    Memory memory;
    Frame frame(body(input.program), memory);
    ASSERT_TRUE(frame.initialize({}));
    const auto& first = frame.body.instructions.front();
    auto stored = evaluate_instruction(frame, first);
    ASSERT_TRUE(stored) << stored.error.message;
    EXPECT_FALSE(stored->has_value());
    auto loaded = evaluate_instruction(frame, frame.body.instructions.at(first.next));
    ASSERT_TRUE(loaded) << loaded.error.message;
    ASSERT_TRUE(loaded->has_value());
    ASSERT_TRUE(std::holds_alternative<Scalar>(**loaded));
    EXPECT_EQ(signed_value(std::get<Scalar>(**loaded)), 42);
}
TEST(InterpreterEvaluate, MissingInitializationAndUnsupportedInstructionAreExplicit) {
    Parsed input("function @local() -> i64 {\nslot $value : i64\nblock ^entry:\n%v = load i64 $value\nreturn i64 %v\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    Memory memory;
    Frame frame(body(input.program), memory);
    ASSERT_TRUE(frame.initialize({}));
    auto missing = evaluate_instruction(frame, frame.body.instructions.front());
    EXPECT_FALSE(missing);
    EXPECT_EQ(missing.error.code, ErrorCode::uninitialized);
    auto unsupported = evaluate_instruction(frame, frame.body.instructions.back());
    EXPECT_FALSE(unsupported);
    EXPECT_EQ(unsupported.error.code, ErrorCode::unsupported);
}
}

