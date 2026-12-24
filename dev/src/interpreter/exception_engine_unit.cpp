// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"

namespace cxc::interpret {
using namespace test;
namespace {
const char* runtime =
    "declare global @int_type : i8\n"
    "declare global @other_type : i8\n"
    "declare function @__cxa_allocate_exception(%size : i64) -> ptr\n"
    "declare function @__cxa_throw(%object : ptr, %type : ptr, %destroy : ptr) -> void\n"
    "declare function @__cxa_begin_catch(%object : ptr) -> ptr\n"
    "declare function @__cxa_end_catch() -> void\n"
    "declare function @__cxa_rethrow() -> void\n";
const char* raise =
    "function @raise() -> void {\nblock ^entry:\n"
    "%object = call ptr @__cxa_allocate_exception(4)\n"
    "store i32 42, %object\n%type = addr ptr @int_type\n"
    "call void @__cxa_throw(%object, %type, 0)\nunreachable\n}\n";
void typed_rtti(lowir::Program& program) {
    for (auto& symbol : program.symbols) {
        const std::string_view name = program.spelling(symbol.name);
        if (name == "int_type" || name == "other_type") symbol.metadata.role = ir_model::SR_RTTI_DATA;
    }
}
}
TEST(InterpreterExceptions, FrontendRuntimeThrowSelectsExactTypeBeforeCatchAll) {
    Parsed input(std::string(runtime) + raise +
        "function @entry() -> i32 {\nblock ^entry:\neh_try ^handler\n"
        "call void @raise()\neh_end\nreturn i32 -1\n"
        "block ^handler:\neh_catch @other_type, 3\neh_catch @int_type, 7\neh_catch_all, 9\n"
        "%token = exception ptr\n%selector = exception_selector i32\n"
        "%selected = compare eq i32 %selector, 7\nbranch %selected, ^caught, ^bad\n"
        "block ^caught:\n%object = call ptr @__cxa_begin_catch(%token)\n"
        "%answer = load i32 %object\ncall void @__cxa_end_catch()\nreturn i32 %answer\n"
        "block ^bad:\nreturn i32 -2\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    typed_rtti(input.program);
    auto result = Engine(input.program).run("entry");
    ASSERT_TRUE(result) << result.error.message;
    ASSERT_NE(scalar(result), nullptr);
    EXPECT_EQ(signed_value(*scalar(result)), 42);
}
TEST(InterpreterExceptions, CleanupRunsBeforeCallerHandlerAndResumesOriginalException) {
    Parsed input(std::string(runtime) + raise +
        "global @order : i32 = zero\n"
        "function @inner() -> void {\nblock ^entry:\neh_cleanup ^cleanup\n"
        "call void @raise()\neh_end\nreturn void\n"
        "block ^cleanup:\neh_cleanup\n%token = exception ptr\n"
        "store i32 21, @order\neh_end\nresume\n}\n"
        "function @entry() -> i32 {\nblock ^entry:\neh_try ^handler\n"
        "call void @inner()\neh_end\nreturn i32 -1\n"
        "block ^handler:\neh_catch_all, 1\n%token = exception ptr\n"
        "%object = call ptr @__cxa_begin_catch(%token)\n%order = load i32 @order\n"
        "call void @__cxa_end_catch()\nreturn i32 %order\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    typed_rtti(input.program);
    auto result = Engine(input.program).run("entry");
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(signed_value(*scalar(result)), 21);
}
TEST(InterpreterExceptions, CatchRethrowEndsInnerCatchWithoutDestroyingPayload) {
    Parsed input(std::string(runtime) + raise +
        "function @inner() -> void {\nblock ^entry:\neh_try ^handler\n"
        "call void @raise()\neh_end\nreturn void\n"
        "block ^handler:\neh_catch_all, 1\n%token = exception ptr\n"
        "%object = call ptr @__cxa_begin_catch(%token)\neh_cleanup ^leave\n"
        "store i32 43, %object\ncall void @__cxa_rethrow()\nunreachable\n"
        "block ^leave:\n%again = exception ptr\ncall void @__cxa_end_catch()\neh_end\nresume\n}\n"
        "function @entry() -> i32 {\nblock ^entry:\neh_try ^handler\n"
        "call void @inner()\neh_end\nreturn i32 -1\n"
        "block ^handler:\neh_catch @int_type, 1\n%token = exception ptr\n"
        "%object = call ptr @__cxa_begin_catch(%token)\n%value = load i32 %object\n"
        "call void @__cxa_end_catch()\nreturn i32 %value\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    typed_rtti(input.program);
    auto result = Engine(input.program).run("entry");
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(signed_value(*scalar(result)), 43);
}
TEST(InterpreterExceptions, ExceptionDestructorRunsOnceAtLastCatchAndPayloadBecomesStale) {
    Parsed input(std::string(runtime) +
        "global @destroyed : i32 = zero\n"
        "function @destroy(%object : ptr) -> void {\nblock ^entry:\n"
        "%old = load i32 @destroyed\n%next = binary add i32 %old, 1\n"
        "store i32 %next, @destroyed\nreturn void\n}\n"
        "function @entry() -> i32 {\nblock ^entry:\neh_try ^handler\n"
        "%object = call ptr @__cxa_allocate_exception(4)\nstore i32 42, %object\n"
        "%type = addr ptr @int_type\n%destructor = addr ptr @destroy\n"
        "call void @__cxa_throw(%object, %type, %destructor)\nunreachable\n"
        "block ^handler:\neh_catch_all, 1\n%token = exception ptr\n"
        "%caught = call ptr @__cxa_begin_catch(%token)\ncall void @__cxa_end_catch()\n"
        "%count = load i32 @destroyed\nreturn i32 %count\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    typed_rtti(input.program);
    Engine engine(input.program);
    auto result = engine.run("entry");
    ASSERT_TRUE(result) << result.error.message;
    EXPECT_EQ(signed_value(*scalar(result)), 1);
    // A second invocation owns a new set of globals and exception objects.
    auto again = engine.run("entry");
    ASSERT_TRUE(again) << again.error.message;
    EXPECT_EQ(signed_value(*scalar(again)), 1);
}
TEST(InterpreterExceptions, UncaughtAndRethrowWithoutCatchAreStructuredErrors) {
    Parsed input(std::string(runtime) + raise +
        "function @entry() -> void {\nblock ^entry:\ncall void @raise()\nreturn void\n}\n"
        "function @bad_rethrow() -> void {\nblock ^entry:\ncall void @__cxa_rethrow()\nunreachable\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    typed_rtti(input.program);
    auto thrown = Engine(input.program).run("entry");
    ASSERT_FALSE(thrown);
    EXPECT_EQ(thrown.error.code, ErrorCode::uncaught_exception);
    ASSERT_LT(thrown.error.symbol, input.program.symbols.size());
    EXPECT_STREQ(input.program.spelling(input.program.symbols[thrown.error.symbol].name), "raise");
    EXPECT_NE(thrown.error.instruction, lowir::kNoId);
    auto rethrown = Engine(input.program).run("bad_rethrow");
    ASSERT_FALSE(rethrown);
    EXPECT_EQ(rethrown.error.code, ErrorCode::terminated);
}
TEST(InterpreterExceptions, OpaqueFunctionAndRttiPointersSurviveMemoryWithoutBecomingHostAddresses) {
    Parsed input(std::string(runtime) + raise);
    ASSERT_TRUE(input.read) << input.error;
    typed_rtti(input.program);
    Memory memory;
    auto globals = Globals::create(input.program, memory);
    ASSERT_TRUE(globals) << globals.error.message;
    auto token = globals->address(0);
    ASSERT_TRUE(token);
    auto cell = memory.allocate(memory.pointer_width());
    ASSERT_TRUE(cell);
    ASSERT_TRUE(memory.store_pointer(*cell, *token));
    auto loaded = memory.load_pointer(*cell);
    ASSERT_TRUE(loaded);
    EXPECT_NE(loaded->generation, 0u);
    auto identity = globals->symbol(*loaded);
    ASSERT_TRUE(identity); EXPECT_EQ(*identity, 0u);
    EXPECT_FALSE(memory.load(*loaded, K::I8));
    EXPECT_FALSE(memory.advance(*loaded, 1));
    ASSERT_TRUE(memory.release(*cell));
}
TEST(InterpreterExceptions, SourceFilenameSurvivesProgramAndKeepsOriginalThrowPoint) {
    auto failure = [] {
        Parsed input(std::string(runtime) + raise +
            "function @entry() -> void {\nblock ^entry:\ncall void @raise()\nreturn void\n}\n");
        EXPECT_TRUE(input.read) << input.error;
        typed_rtti(input.program);
        const auto file = input.program.names.intern("owned-throw.cpp", 15);
        for (auto& function : input.program.functions) {
            if (!function.body) continue;
            auto& body = *function.body;
            body.locations.push_back({file, 73, 11, 0});
            for (auto& instruction : body.instructions) instruction.location = 1;
        }
        auto result = Engine(input.program).run("entry");
        EXPECT_FALSE(result);
        return result.error;
    }();
    EXPECT_EQ(failure.code, ErrorCode::uncaught_exception);
    EXPECT_EQ(failure.source_file, "owned-throw.cpp");
    EXPECT_EQ(failure.location.line, 73u); EXPECT_EQ(failure.location.column, 11u);
}
} // namespace cxc::interpret
