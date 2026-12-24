// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
namespace cxc::interpret {
using namespace test;
namespace {
const char* guards =
    "global @guard : i64 = zero\n"
    "declare function @__cxa_guard_acquire(%guard : ptr) -> i32\n"
    "declare function @__cxa_guard_release(%guard : ptr) -> void\n"
    "declare function @__cxa_guard_abort(%guard : ptr) -> void\n";
}
TEST(InterpreterStaticLifetime, GuardAbortRetriesAndReleasePublishesTheActualFirstByte) {
    Parsed input(std::string(guards) +
        "function @entry() -> i32 {\nblock ^entry:\n"
        "%first = call i32 @__cxa_guard_acquire(@guard)\ncall void @__cxa_guard_abort(@guard)\n"
        "%retry = call i32 @__cxa_guard_acquire(@guard)\ncall void @__cxa_guard_release(@guard)\n"
        "%done = call i32 @__cxa_guard_acquire(@guard)\n%flag = load i8 @guard\n"
        "%ready = compare eq i8 %flag, 1\nbranch %ready, ^check, ^bad\n"
        "block ^check:\n%one = binary add i32 %first, %retry\n%two = binary add i32 %one, %done\n"
        "%result = binary mul i32 %two, 21\nreturn i32 %result\nblock ^bad:\nreturn i32 -1\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    Engine engine(input.program);
    for (unsigned run = 0; run != 2; ++run) {
        auto result = engine.run("entry");
        ASSERT_TRUE(result) << result.error.message; EXPECT_EQ(signed_value(*scalar(result)), 42);
    }
}
TEST(InterpreterStaticLifetime, RecursiveInitializationAndUnacquiredReleaseAreExplicitErrors) {
    Parsed input(std::string(guards) +
        "function @recursive() -> i32 {\nblock ^entry:\n%first = call i32 @__cxa_guard_acquire(@guard)\n"
        "%again = call i32 @__cxa_guard_acquire(@guard)\nreturn i32 %again\n}\n"
        "function @unacquired() -> void {\nblock ^entry:\ncall void @__cxa_guard_release(@guard)\nreturn void\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto recursive = Engine(input.program).run("recursive");
    ASSERT_FALSE(recursive); EXPECT_EQ(recursive.error.code, ErrorCode::terminated);
    auto release = Engine(input.program).run("unacquired");
    ASSERT_FALSE(release); EXPECT_EQ(release.error.code, ErrorCode::malformed);
}
TEST(InterpreterStaticLifetime, ExitCallbacksAreLifoReentrantAndPrecedeNativeFiniHooks) {
    Parsed input(
        "declare function @atexit(%callback : ptr) -> i32\n"
        "declare function @putchar(%byte : i32) -> i32\n"
        "global @fini_table : ptr = addr @fini\n"
        "function @a() -> void {\nblock ^entry:\n%ignored = call i32 @putchar(65)\nreturn void\n}\n"
        "function @c() -> void {\nblock ^entry:\n%ignored = call i32 @putchar(67)\nreturn void\n}\n"
        "function @b() -> void {\nblock ^entry:\n%ignored = call i32 @putchar(66)\n"
        "%registered = call i32 @atexit(@c)\nreturn void\n}\n"
        "function @fini() -> void {\nblock ^entry:\n%ignored = call i32 @putchar(70)\nreturn void\n}\n"
        "function @entry() -> i32 {\nblock ^entry:\n%first = call i32 @atexit(@a)\n"
        "%second = call i32 @atexit(@b)\nreturn i32 42\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    constexpr char section[] = ".fini_array.65535";
    for (auto& symbol : input.program.symbols)
        if (std::string_view(input.program.spelling(symbol.name)) == "fini_table")
            symbol.metadata.section = input.program.names.intern(section, sizeof(section) - 1);
    std::string output;
    HostIO io([&](std::uint8_t byte) { output.push_back(static_cast<char>(byte)); return Result<bool>::success(true); }, {}, 32);
    Engine engine(input.program, {}, {}, &io);
    auto first = engine.run("entry"); ASSERT_TRUE(first) << first.error.message;
    EXPECT_EQ(signed_value(*scalar(first)), 42); EXPECT_EQ(output, "BCAF");
    auto second = engine.run("entry"); ASSERT_TRUE(second) << second.error.message;
    EXPECT_EQ(output, "BCAFBCAF");
}
TEST(InterpreterStaticLifetime, RegistrationCapacityReturnsFailureAndNeverInventsCallbackExecution) {
    Parsed input(
        "declare function @atexit(%callback : ptr) -> i32\n"
        "function @callback() -> void {\nblock ^entry:\nreturn void\n}\n"
        "function @entry() -> i32 {\nblock ^entry:\n%result = call i32 @atexit(@callback)\nreturn i32 %result\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    Limits limits; limits.memory.max_objects = 0;
    auto result = Engine(input.program, limits).run("entry");
    ASSERT_TRUE(result) << result.error.message; EXPECT_EQ(signed_value(*scalar(result)), -1);
}
}
