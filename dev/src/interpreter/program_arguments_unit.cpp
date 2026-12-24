// SPDX-License-Identifier: Apache-2.0
#include "program_arguments.hpp"
#include "test_support.hpp"

namespace cxc::interpret {
using namespace test;
namespace {
Result<Address> argument(Memory& memory, Address table, std::size_t index) {
    auto cell = memory.advance(table, static_cast<std::int64_t>(index * memory.pointer_width()));
    return cell ? memory.load_pointer(*cell) : Result<Address>::failure(cell.error);
}
std::string contents(Memory& memory, Address address, std::size_t length) {
    std::string result;
    for (std::size_t index = 0; index < length; ++index) {
        auto byte = memory.advance(address, static_cast<std::int64_t>(index));
        EXPECT_TRUE(byte);
        if (!byte) return {};
        auto loaded = memory.load(*byte, K::U8);
        EXPECT_TRUE(loaded);
        if (!loaded) return {};
        result.push_back(static_cast<char>(loaded->bits));
    }
    return result;
}
}
TEST(InterpreterProgramArguments, WritableStringsNullTerminatorAndTargetWidthAreOwned) {
    for (const auto width : {4u, 8u}) {
        Memory memory({4096, 16}, width);
        auto owned = ProgramArguments::create(memory, "demo", {"", "a b", "\xc3\xa9"});
        ASSERT_TRUE(owned) << owned.error.message;
        EXPECT_EQ(owned->argc().kind, K::I32);
        EXPECT_EQ(owned->argc().bits, 4u);
        auto name = argument(memory, owned->argv(), 0), empty = argument(memory, owned->argv(), 1);
        auto spaced = argument(memory, owned->argv(), 2), unicode = argument(memory, owned->argv(), 3);
        auto null = argument(memory, owned->argv(), 4);
        ASSERT_TRUE(name); ASSERT_TRUE(empty); ASSERT_TRUE(spaced); ASSERT_TRUE(unicode); ASSERT_TRUE(null);
        EXPECT_EQ(contents(memory, *name, 5), std::string("demo\0", 5));
        EXPECT_EQ(contents(memory, *empty, 1), std::string(1, '\0'));
        EXPECT_EQ(contents(memory, *spaced, 4), std::string("a b\0", 4));
        EXPECT_EQ(contents(memory, *unicode, 3), std::string("\xc3\xa9\0", 3));
        EXPECT_EQ(null->allocation, lowir::kNoId);
        EXPECT_FALSE(argument(memory, owned->argv(), 5));
        EXPECT_FALSE(memory.load(owned->argv(), width == 8 ? K::I64 : K::U32));
        ASSERT_TRUE(memory.store(*spaced, integer(K::U8, 'A')));
        EXPECT_EQ(contents(memory, *spaced, 4), std::string("A b\0", 4));
        auto past_string = memory.advance(*spaced, 4);
        ASSERT_TRUE(past_string);
        EXPECT_FALSE(memory.load(*past_string, K::U8));
    }
}
TEST(InterpreterProgramArguments, ReleaseAndReallocationInvalidateEveryPreviousArgumentAddress) {
    Memory memory({256, 4});
    Address old_table, old_string;
    {
        auto owned = ProgramArguments::create(memory, "demo", {"one"});
        ASSERT_TRUE(owned);
        old_table = owned->argv();
        auto value = argument(memory, old_table, 1);
        ASSERT_TRUE(value); old_string = *value;
    }
    EXPECT_EQ(memory.live_bytes(), 0u);
    auto replacement = ProgramArguments::create(memory, "next", {"two"});
    ASSERT_TRUE(replacement);
    EXPECT_FALSE(memory.load_pointer(old_table));
    EXPECT_FALSE(memory.load(old_string, K::U8));
    auto fresh = argument(memory, replacement->argv(), 1);
    ASSERT_TRUE(fresh); EXPECT_EQ(contents(memory, *fresh, 4), std::string("two\0", 4));
}
TEST(InterpreterProgramArguments, BudgetObjectFailureAndMalformedInputReleasePartialOwnership) {
    Memory too_small({16, 16});
    auto bytes = ProgramArguments::create(too_small, "demo", {"argument"});
    ASSERT_FALSE(bytes); EXPECT_EQ(bytes.error.code, ErrorCode::limit); EXPECT_EQ(too_small.live_bytes(), 0u);
    Memory too_few_objects({1024, 2});
    auto objects = ProgramArguments::create(too_few_objects, "demo", {"argument"});
    ASSERT_FALSE(objects); EXPECT_EQ(objects.error.code, ErrorCode::limit); EXPECT_EQ(too_few_objects.live_bytes(), 0u);
    auto recovery = ProgramArguments::create(too_few_objects, "ok", {});
    ASSERT_TRUE(recovery);
    Memory memory;
    auto embedded = ProgramArguments::create(memory, "demo", {std::string("a\0b", 3)});
    ASSERT_FALSE(embedded); EXPECT_EQ(embedded.error.code, ErrorCode::malformed); EXPECT_EQ(memory.live_bytes(), 0u);
    auto excess = ProgramArguments::create(memory, "demo", std::vector<std::string>(257, ""));
    ASSERT_FALSE(excess); EXPECT_EQ(excess.error.code, ErrorCode::limit);
    Memory no_layout({}, 0);
    auto unavailable = ProgramArguments::create(no_layout, "demo", {});
    ASSERT_FALSE(unavailable); EXPECT_EQ(unavailable.error.code, ErrorCode::unsupported);
}
TEST(InterpreterProgramArguments, ActualEntryReadsSymbolicArgvOn32And64BitTargets) {
    for (const auto* target : {"linux", "i386"}) {
        Parsed input(std::string("target ") + target + " 1\n"
            "function @main(%argc : i32, %argv : ptr) -> i32 {\nblock ^entry:\n"
            "%cell = index ptr %argv, 1\n%first = load ptr %cell\n%byte = load u8 %first\n"
            "%number = convert zext i32 u8 %byte\n%answer = binary add i32 %argc, %number\nreturn i32 %answer\n}\n");
        ASSERT_TRUE(input.read) << input.error;
        Limits limits; limits.memory = {128, 3};
        Engine engine(input.program, limits);
        for (unsigned invocation = 0; invocation < 8; ++invocation) {
            auto execution = engine.run_argv("main", "demo", {"("});
            ASSERT_TRUE(execution) << execution.error.message;
            ASSERT_NE(scalar(execution), nullptr); EXPECT_EQ(signed_value(*scalar(execution)), 42);
        }
    }
}
TEST(InterpreterProgramArguments, RealEntryCanReadTheNullCellAtArgc) {
    Parsed input("function @main(%argc : i32, %argv : ptr) -> i32 {\nblock ^entry:\n"
        "%cell = index ptr %argv, %argc\n%end = load ptr %cell\n%null = cmp eq ptr %end, 0\n"
        "%answer = convert trunc i32 i64 %null\nreturn i32 %answer\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto execution = Engine(input.program).run_argv("main", "demo", {"", "-flag", "a b"});
    ASSERT_TRUE(execution) << execution.error.message;
    ASSERT_NE(scalar(execution), nullptr); EXPECT_EQ(signed_value(*scalar(execution)), 1);
}
TEST(InterpreterProgramArguments, EntrySignatureAndFailedExecutionDoNotLeakArgumentObjects) {
    Parsed zero("function @main() -> i32 {\nblock ^entry:\nreturn i32 0\n}\n");
    ASSERT_TRUE(zero.read) << zero.error;
    auto mismatch = Engine(zero.program).run_argv("main", "demo", {});
    ASSERT_FALSE(mismatch); EXPECT_EQ(mismatch.error.code, ErrorCode::unsupported);
    Parsed input("function @main(%argc : i32, %argv : ptr) -> i32 {\nblock ^entry:\nreturn i32 %argc\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    Limits limits; limits.max_steps = 0; limits.memory = {64, 3};
    Engine engine(input.program, limits);
    for (unsigned invocation = 0; invocation < 4; ++invocation) {
        auto exhausted = engine.run_argv("main", "demo", {"x"});
        ASSERT_FALSE(exhausted); EXPECT_EQ(exhausted.error.code, ErrorCode::limit);
        EXPECT_EQ(exhausted.error.message, "instruction budget exceeded");
    }
    EXPECT_FALSE(engine.run_argv("absent", "demo", {}));
}
} // namespace cxc::interpret
