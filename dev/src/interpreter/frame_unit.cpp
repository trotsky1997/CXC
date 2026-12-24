// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
namespace cxc::interpret {
using namespace test;
TEST(InterpreterFrame, ParametersRetainKindsAndMissingTemporariesFail) {
    Parsed input("function @identity(%x : i64) -> i64 {\nblock ^entry:\nreturn i64 %x\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    Memory memory;
    Frame frame(body(input.program), memory);
    ASSERT_TRUE(frame.initialize({integer(K::I64, 17)}));
    auto value = scalar_operand(frame, lowir::Value::temp(0), K::I64);
    ASSERT_TRUE(value);
    EXPECT_EQ(signed_value(*value), 17);
    auto mismatch = frame.operand(lowir::Value::temp(0), K::F64);
    EXPECT_FALSE(mismatch);
    EXPECT_EQ(mismatch.error.code, ErrorCode::type);
    auto absent = frame.operand(lowir::Value::temp(99), K::I64);
    EXPECT_FALSE(absent);
    EXPECT_EQ(absent.error.code, ErrorCode::uninitialized);
}
TEST(InterpreterFrame, WrongArityAndKindDoNotInitializeParameters) {
    Parsed input("function @identity(%x : i64) -> i64 {\nblock ^entry:\nreturn i64 %x\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    Memory memory;
    Frame missing(body(input.program), memory);
    auto arity = missing.initialize({});
    EXPECT_FALSE(arity);
    EXPECT_EQ(arity.error.code, ErrorCode::malformed);
    Frame wrong(body(input.program), memory);
    auto type = wrong.initialize({integer(K::I32, 1)});
    EXPECT_FALSE(type);
    EXPECT_EQ(type.error.code, ErrorCode::type);
}
TEST(InterpreterFrame, LocalStorageLifetimeEndsWithFrame) {
    Parsed input("function @local() -> i64 {\nslot $value : i64\nblock ^entry:\nreturn i64 0\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    Memory memory;
    Address saved;
    {
        Frame frame(body(input.program), memory);
        ASSERT_TRUE(frame.initialize({}));
        ASSERT_EQ(frame.slots.size(), 1u);
        saved = frame.slots.front();
        ASSERT_TRUE(memory.store(saved, integer(K::I64, 42)));
        EXPECT_EQ(memory.live_bytes(), 8u);
    }
    EXPECT_EQ(memory.live_bytes(), 0u);
    auto stale = memory.load(saved, K::I64);
    EXPECT_FALSE(stale);
    EXPECT_EQ(stale.error.code, ErrorCode::invalid_address);
}
}

