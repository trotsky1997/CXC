// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include "call_target.hpp"
namespace cxc::interpret {
using namespace test;
TEST(InterpreterCallTargets, FunctionAddressStoredInTypedGlobalCallsRealLocalBody) {
    Parsed input(
        "global @callback : ptr = addr @increment\n"
        "function @increment(%x : i32) -> i32 {\nblock ^entry:\n"
        "%next = binary add i32 %x, 1\nreturn i32 %next\n}\n"
        "function @entry() -> i32 {\nblock ^entry:\n%fn = load ptr @callback\n"
        "%result = call i32 %fn(41) as (%argument : i32) -> i32\nreturn i32 %result\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto result = Engine(input.program).run("entry");
    ASSERT_TRUE(result) << result.error.message;
    ASSERT_NE(scalar(result), nullptr); EXPECT_EQ(signed_value(*scalar(result)), 42);
}
TEST(InterpreterCallTargets, FunctionTableAndSymbolicPointerResultStayInsideOwnedMemory) {
    Parsed input(
        "global @value : i32 = 42\n"
        "global @table = { ptr addr @identity }\n"
        "function @identity(%p : ptr) -> ptr {\nblock ^entry:\nreturn ptr %p\n}\n"
        "function @entry() -> i32 {\nblock ^entry:\n%fn = load ptr @table\n"
        "%p = call ptr %fn(@value) as (%address : ptr) -> ptr\n"
        "%result = load i32 %p\nreturn i32 %result\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto result = Engine(input.program).run("entry");
    ASSERT_TRUE(result) << result.error.message; EXPECT_EQ(signed_value(*scalar(result)), 42);
}
TEST(InterpreterCallTargets, NullDataAndWrongFunctionAbiAreStructuredFailures) {
    Parsed input(
        "global @data : i32 = 42\n"
        "function @wide(%x : i64) -> i64 {\nblock ^entry:\nreturn i64 %x\n}\n"
        "function @wrong() -> i32 {\nblock ^entry:\n%fn = addr ptr @wide\n"
        "%r = call i32 %fn(42) as (%x : i32) -> i32\nreturn i32 %r\n}\n"
        "function @data_call() -> i32 {\nblock ^entry:\n%fn = addr ptr @data\n"
        "%r = call i32 %fn() as () -> i32\nreturn i32 %r\n}\n"
        "function @null_call() -> i32 {\nblock ^entry:\n%fn = copy ptr 0\n"
        "%r = call i32 %fn() as () -> i32\nreturn i32 %r\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto wrong = Engine(input.program).run("wrong");
    ASSERT_FALSE(wrong); EXPECT_EQ(wrong.error.code, ErrorCode::type);
    auto data = Engine(input.program).run("data_call");
    ASSERT_FALSE(data); EXPECT_EQ(data.error.code, ErrorCode::type);
    auto null = Engine(input.program).run("null_call");
    ASSERT_FALSE(null); EXPECT_EQ(null.error.code, ErrorCode::invalid_address);
}
TEST(InterpreterCallTargets, ExplicitSignatureIsRequiredAndDoesNotGrantForeignImports) {
    Parsed input(
        "declare function @unavailable_host_service() -> i32\n"
        "function @entry() -> i32 {\nblock ^entry:\n%fn = addr ptr @unavailable_host_service\n"
        "%r = call i32 %fn() as () -> i32\nreturn i32 %r\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto external = Engine(input.program).run("entry");
    ASSERT_FALSE(external); EXPECT_EQ(external.error.code, ErrorCode::external_call);
    for (auto& function : input.program.functions) if (function.body)
        for (auto& instruction : function.body->instructions) if (instruction.op == lowir::Opcode::Call)
            instruction.flags &= ~lowir::IF_SIGNATURE;
    auto unstated = Engine(input.program).run("entry");
    ASSERT_FALSE(unstated); EXPECT_EQ(unstated.error.code, ErrorCode::unsupported);
}
TEST(InterpreterCallTargets, RecursiveCallbacksConsumeOrdinaryCallDepthBudget) {
    Parsed input(
        "function @repeat(%next : ptr) -> i32 {\nblock ^entry:\n"
        "%r = call i32 %next(%next) as (%callback : ptr) -> i32\nreturn i32 %r\n}\n"
        "function @entry() -> i32 {\nblock ^entry:\n%fn = addr ptr @repeat\n"
        "%r = call i32 @repeat(%fn)\nreturn i32 %r\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    Limits limits; limits.max_call_depth = 5;
    auto result = Engine(input.program, limits).run("entry");
    ASSERT_FALSE(result); EXPECT_EQ(result.error.code, ErrorCode::limit);
    EXPECT_NE(result.error.message.find("depth"), std::string::npos);
}
TEST(InterpreterCallTargets, CallbackThrowUsesCallerHandlerAndOwnedExceptionLifetime) {
    Parsed input(
        "declare global @int_type : i8\n"
        "declare function @__cxa_allocate_exception(%size : i64) -> ptr\n"
        "declare function @__cxa_throw(%object : ptr, %type : ptr, %destroy : ptr) -> void\n"
        "declare function @__cxa_begin_catch(%object : ptr) -> ptr\n"
        "declare function @__cxa_end_catch() -> void\n"
        "function @raise() -> void {\nblock ^entry:\n%object = call ptr @__cxa_allocate_exception(4)\n"
        "store i32 42, %object\n%type = addr ptr @int_type\n"
        "call void @__cxa_throw(%object, %type, 0)\nunreachable\n}\n"
        "function @entry() -> i32 {\nblock ^entry:\neh_try ^handler\n%fn = addr ptr @raise\n"
        "call void %fn() as () -> void\neh_end\nreturn i32 -1\n"
        "block ^handler:\neh_catch @int_type, 1\n%token = exception ptr\n"
        "%object = call ptr @__cxa_begin_catch(%token)\n%answer = load i32 %object\n"
        "call void @__cxa_end_catch()\nreturn i32 %answer\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    for (auto& symbol : input.program.symbols)
        if (std::string_view(input.program.spelling(symbol.name)) == "int_type") symbol.metadata.role = ir_model::SR_RTTI_DATA;
    auto result = Engine(input.program).run("entry");
    ASSERT_TRUE(result) << result.error.message; EXPECT_EQ(signed_value(*scalar(result)), 42);
}
}
