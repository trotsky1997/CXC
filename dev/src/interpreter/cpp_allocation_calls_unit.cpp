// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
namespace cxc::interpret {
using namespace test;
namespace {
const char* declarations =
    "declare function @cppgm_builtin_operator_new(%bytes : i64) -> ptr\n"
    "declare function @cppgm_builtin_operator_delete(%object : ptr) -> void\n";
}
TEST(InterpreterCppAllocation, BasicNewDeleteUseOwnedMemoryAndTypedLoads) {
    Parsed input(std::string(declarations) +
        "function @entry() -> i32 {\nblock ^entry:\n%object = call ptr @cppgm_builtin_operator_new(4)\n"
        "store i32 42, %object\n%answer = load i32 %object\n"
        "call void @cppgm_builtin_operator_delete(%object)\nreturn i32 %answer\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto result = Engine(input.program).run("entry");
    ASSERT_TRUE(result) << result.error.message; EXPECT_EQ(signed_value(*scalar(result)), 42);
}
TEST(InterpreterCppAllocation, ZeroSizedNewIsNonNullAndDeleteMakesPointersStale) {
    Parsed input(std::string(declarations) +
        "function @entry() -> i32 {\nblock ^entry:\n%a = call ptr @cppgm_builtin_operator_new(0)\n"
        "%b = call ptr @cppgm_builtin_operator_new(0)\n%equal = compare eq ptr %a, %b\n"
        "call void @cppgm_builtin_operator_delete(%a)\ncall void @cppgm_builtin_operator_delete(%b)\n"
        "branch %equal, ^bad, ^good\nblock ^bad:\nreturn i32 1\nblock ^good:\nreturn i32 42\n}\n"
        "function @stale() -> i32 {\nblock ^entry:\n%p = call ptr @cppgm_builtin_operator_new(4)\n"
        "store i32 42, %p\ncall void @cppgm_builtin_operator_delete(%p)\n"
        "%value = load i32 %p\nreturn i32 %value\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto zero = Engine(input.program).run("entry");
    ASSERT_TRUE(zero) << zero.error.message; EXPECT_EQ(signed_value(*scalar(zero)), 42);
    auto stale = Engine(input.program).run("stale");
    ASSERT_FALSE(stale); EXPECT_EQ(stale.error.code, ErrorCode::invalid_address);
}
TEST(InterpreterCppAllocation, ExhaustionIsAnExplicitExecutionLimitRatherThanNullSuccess) {
    Parsed input(std::string(declarations) +
        "function @entry() -> ptr {\nblock ^entry:\n%p = call ptr @cppgm_builtin_operator_new(32)\nreturn ptr %p\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    Limits limits; limits.memory.max_bytes = 16;
    auto result = Engine(input.program, limits).run("entry");
    ASSERT_FALSE(result); EXPECT_EQ(result.error.code, ErrorCode::limit);
}
TEST(InterpreterCppAllocation, ProgramReplacementBodyRunsBeforeRuntimeRoleImport) {
    Parsed input(
        "declare function @malloc(%size : i64) -> ptr\n"
        "declare function @cppgm_builtin_operator_delete(%object : ptr) -> void\n"
        "function @cppgm_builtin_operator_new(%size : i64) -> ptr {\nblock ^entry:\n"
        "%p = call ptr @malloc(%size)\nstore i32 42, %p\nreturn ptr %p\n}\n"
        "function @entry() -> i32 {\nblock ^entry:\n%p = call ptr @cppgm_builtin_operator_new(4)\n"
        "%value = load i32 %p\ncall void @cppgm_builtin_operator_delete(%p)\nreturn i32 %value\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    for (auto& symbol : input.program.symbols)
        if (std::string_view(input.program.spelling(symbol.name)) == "cppgm_builtin_operator_new")
            symbol.metadata.role = ir_model::SR_ALLOCATE_MEMORY;
    auto result = Engine(input.program).run("entry");
    ASSERT_TRUE(result) << result.error.message; EXPECT_EQ(signed_value(*scalar(result)), 42);
}
}
