// SPDX-License-Identifier: Apache-2.0
#include "entry_arguments.hpp"
#include "test_support.hpp"
#include <cmath>

namespace cxc::interpret {
using namespace test;
TEST(InterpreterEntryArguments, ExactSignedUnsignedAndBooleanKinds) {
    const auto negative=cli::entry_argument("i8:-128"),positive=cli::entry_argument("u32:4294967295");
    ASSERT_TRUE(negative) << negative.error.message;
    ASSERT_TRUE(positive) << positive.error.message;
    EXPECT_EQ(negative->kind,K::I8); EXPECT_EQ(signed_value(*negative),-128);
    EXPECT_EQ(positive->kind,K::U32); EXPECT_EQ(positive->bits,4294967295ull);
    const auto yes=cli::entry_argument("i1:true"),no=cli::entry_argument("i1:0");
    ASSERT_TRUE(yes); ASSERT_TRUE(no); EXPECT_TRUE(truth(*yes)); EXPECT_FALSE(truth(*no));
    const auto minimum=cli::entry_argument("i64:-9223372036854775808");
    ASSERT_TRUE(minimum); EXPECT_EQ(minimum->bits,0x8000000000000000ull);
}
TEST(InterpreterEntryArguments, OutOfRangeDoesNotWrapIntoEntryValues) {
    for(const auto* argument:{"i8:128","i16:-32769","u8:256","i32:2147483648","i64:9223372036854775808"}) {
        const auto parsed=cli::entry_argument(argument);
        ASSERT_FALSE(parsed) << argument;
        EXPECT_EQ(parsed.error.code,ErrorCode::overflow);
    }
    EXPECT_FALSE(cli::entry_argument("i1:2"));
    EXPECT_FALSE(cli::entry_argument("u32:-1"));
}
TEST(InterpreterEntryArguments, FloatingKindsRetainTheirDeclaredPayload) {
    const auto single=cli::entry_argument("f32:1.5"),wide=cli::entry_argument("f64:-2.25");
    ASSERT_TRUE(single); ASSERT_TRUE(wide);
    EXPECT_EQ(single->kind,K::F32); EXPECT_EQ(float_value(*single),1.5);
    EXPECT_EQ(wide->kind,K::F64); EXPECT_EQ(float_value(*wide),-2.25);
    EXPECT_FALSE(cli::entry_argument("f32:1e100"));
    EXPECT_FALSE(cli::entry_argument("f64:nan"));
    EXPECT_FALSE(cli::entry_argument("f64:1.2trailing"));
}
TEST(InterpreterEntryArguments, ParsedArgumentsReachTheRealTypedFunction) {
    Parsed input("function @add(%left : i32, %right : i32) -> i32 {\nblock ^entry:\n"
        "%answer = binary add i32 %left, %right\nreturn i32 %answer\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    const auto left=cli::entry_argument("i32:20"),right=cli::entry_argument("i32:22");
    ASSERT_TRUE(left); ASSERT_TRUE(right);
    const auto execution=Engine(input.program).run("add",{*left,*right});
    ASSERT_TRUE(execution) << execution.error.message;
    ASSERT_NE(scalar(execution),nullptr); EXPECT_EQ(signed_value(*scalar(execution)),42);
    const auto wrong=Engine(input.program).run("add",{integer(K::I64,20),*right});
    ASSERT_FALSE(wrong); EXPECT_EQ(wrong.error.code,ErrorCode::type);
    EXPECT_FALSE(Engine(input.program).run("add",{*left}));
}
TEST(InterpreterEntryArguments, NoHostPointerOrImplicitProgramArgv) {
    const auto pointer=cli::entry_argument("ptr:4096"),text=cli::entry_argument("string:input");
    ASSERT_FALSE(pointer); ASSERT_FALSE(text);
    EXPECT_EQ(pointer.error.code,ErrorCode::unsupported);
    EXPECT_FALSE(cli::entry_argument("ordinary-argv"));
    EXPECT_FALSE(cli::entry_argument("i32:"));
}
}
