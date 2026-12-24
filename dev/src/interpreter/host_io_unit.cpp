// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include "host_io.hpp"
namespace cxc::interpret {
using namespace test;
TEST(InterpreterHostIO, ExplicitByteCallbacksReceiveOnlySupportedCalls) {
    Memory memory;
    auto storage = memory.allocate(3);
    ASSERT_TRUE(storage);
    const unsigned char text[] = {'h', 'i', 0};
    for (unsigned index = 0; index < 3; ++index) {
        auto at = memory.advance(*storage, index);
        ASSERT_TRUE(at);
        ASSERT_TRUE(memory.store(*at, integer(K::U8, text[index])));
    }
    std::string output;
    unsigned reads = 0;
    HostIO io([&](std::uint8_t byte) {
        output.push_back(static_cast<char>(byte));
        return Result<bool>::success(true);
    }, [&] { return Result<int>::success(reads++ ? -1 : 65); }, 8);
    ASSERT_TRUE(io.dispatch("puts", {RuntimeValue{*storage}}, memory));
    ASSERT_TRUE(io.dispatch("putchar", {RuntimeValue{integer(K::I32, 66)}}, memory));
    EXPECT_EQ(output, "hi\nB");
    auto first = io.dispatch("getchar", {}, memory);
    auto eof = io.dispatch("getchar", {}, memory);
    ASSERT_TRUE(first);
    ASSERT_TRUE(eof);
    EXPECT_EQ(signed_value(std::get<Scalar>(*first)), 65);
    EXPECT_EQ(signed_value(std::get<Scalar>(*eof)), -1);
    auto unknown = io.dispatch("open", {}, memory);
    EXPECT_FALSE(unknown);
    EXPECT_EQ(unknown.error.code, ErrorCode::unsupported);
}
TEST(InterpreterHostIO, OutputBudgetAndCallbackErrorsAreNotSilentlyDropped) {
    Memory memory;
    std::string output;
    HostIO io([&](std::uint8_t byte) {
        output.push_back(static_cast<char>(byte));
        return Result<bool>::success(true);
    }, {}, 1);
    ASSERT_TRUE(io.dispatch("putchar", {RuntimeValue{integer(K::I32, 65)}}, memory));
    auto over = io.dispatch("putchar", {RuntimeValue{integer(K::I32, 66)}}, memory);
    EXPECT_FALSE(over);
    EXPECT_EQ(over.error.code, ErrorCode::limit);
    EXPECT_EQ(output, "A");
    HostIO denied({}, [] { return Result<int>::failure(ErrorCode::unsupported, "input disabled"); }, 1);
    auto read = denied.dispatch("getchar", {}, memory);
    EXPECT_FALSE(read);
    EXPECT_EQ(read.error.code, ErrorCode::unsupported);
}
}

