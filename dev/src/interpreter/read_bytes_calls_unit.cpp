// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include "read_bytes_calls.hpp"
#include <array>

namespace cxc::interpret {
using namespace test;
namespace {
std::uint64_t byte_at(Memory& memory, Address base, std::int64_t offset) {
    auto at=memory.advance(base,offset);
    EXPECT_TRUE(at); if(!at)return 0;
    auto value=memory.load(*at,K::U8);
    EXPECT_TRUE(value); return value?value->bits:0;
}
}
TEST(InterpreterReadBytes, RawBytesShortEofAndTargetSizeAbi) {
    for(unsigned width:{4u,8u}) {
        Memory memory({},width);
        auto buffer=memory.allocate(5); ASSERT_TRUE(buffer);
        std::array<int,3> input{0,255,10};
        std::size_t cursor=0;
        auto read=[&] {return Result<int>::success(cursor<input.size()?input[cursor++]:-1);};
        const auto kind=width==4?K::U32:K::I64;
        auto result=read_bytes_call(memory,{*buffer,integer(kind,5)},read);
        ASSERT_TRUE(result) << result.error.message;
        auto count=std::get_if<Scalar>(&*result);
        ASSERT_NE(count,nullptr); EXPECT_EQ(count->kind,kind); EXPECT_EQ(count->bits,3u);
        EXPECT_EQ(byte_at(memory,*buffer,0),0u);
        EXPECT_EQ(byte_at(memory,*buffer,1),255u);
        EXPECT_EQ(byte_at(memory,*buffer,2),10u);
        auto untouched=memory.advance(*buffer,3); ASSERT_TRUE(untouched);
        EXPECT_FALSE(memory.load(*untouched,K::U8)); // No appended NUL.
        auto eof=read_bytes(memory,*buffer,5,read); ASSERT_TRUE(eof); EXPECT_EQ(*eof,0u);
        auto zero=read_bytes(memory,Address{},0,{}); ASSERT_TRUE(zero); EXPECT_EQ(*zero,0u);
    }
}
TEST(InterpreterReadBytes, InvalidDestinationDoesNotConsumeInput) {
    Memory memory;
    auto buffer=memory.allocate(2); ASSERT_TRUE(buffer);
    unsigned calls=0;
    auto read=[&] {++calls;return Result<int>::success('a');};
    auto bad=read_bytes(memory,*buffer,3,read);
    EXPECT_FALSE(bad); EXPECT_EQ(calls,0u);
    EXPECT_FALSE(memory.load(*buffer,K::U8));
    ASSERT_TRUE(memory.release(*buffer));
    EXPECT_FALSE(read_bytes(memory,*buffer,1,read));
    EXPECT_EQ(calls,0u);
}
TEST(InterpreterReadBytes, BudgetAndCallbackFailureKeepOnlyConsumedPrefix) {
    Memory memory;
    auto buffer=memory.allocate(4); ASSERT_TRUE(buffer);
    unsigned calls=0;
    auto read=[&] {return Result<int>::success('a'+calls++);};
    ReadByteBudget budget{2,0};
    auto result=read_bytes(memory,*buffer,4,read,&budget);
    ASSERT_FALSE(result); EXPECT_EQ(result.error.code,ErrorCode::limit);
    EXPECT_EQ(budget.used,2u); EXPECT_EQ(calls,2u);
    EXPECT_EQ(byte_at(memory,*buffer,0),'a'); EXPECT_EQ(byte_at(memory,*buffer,1),'b');
    calls=0;
    auto faulty=[&] {
        if(calls++==0)return Result<int>::success('x');
        return Result<int>::failure(ErrorCode::external_call,"explicit input fault");
    };
    auto failure=read_bytes(memory,*buffer,3,faulty);
    ASSERT_FALSE(failure); EXPECT_EQ(failure.error.code,ErrorCode::external_call);
    EXPECT_EQ(byte_at(memory,*buffer,0),'x');
    auto invalid=read_bytes(memory,*buffer,1,[]{return Result<int>::success(256);});
    ASSERT_FALSE(invalid); EXPECT_EQ(invalid.error.code,ErrorCode::malformed);
}
TEST(InterpreterReadBytes, HostInputBudgetIsSharedWithGetchar) {
    Memory memory;
    auto buffer=memory.allocate(4); ASSERT_TRUE(buffer);
    unsigned reads=0;
    HostIO host({},[&]{return Result<int>::success('A'+reads++);},0,3);
    auto first=host.dispatch("cx_read_bytes",{*buffer,integer(K::I64,2)},memory);
    ASSERT_TRUE(first); EXPECT_EQ(std::get<Scalar>(*first).bits,2u);
    auto last=host.dispatch("getchar",{},memory);
    ASSERT_TRUE(last); EXPECT_EQ(signed_value(std::get<Scalar>(*last)),'C');
    auto over=host.dispatch("cx_read_bytes",{*buffer,integer(K::I64,1)},memory);
    ASSERT_FALSE(over); EXPECT_EQ(over.error.code,ErrorCode::limit); EXPECT_EQ(reads,3u);
}
TEST(InterpreterReadBytes, NormalEngineExternalUsesTheExplicitCallback) {
    Parsed input(
        "global @buffer : i64 = zero\n"
        "declare function @cx_read_bytes(%p : ptr, %n : i64) -> i64\n"
        "function @entry() -> i64 {\nblock ^entry:\n"
        "%count = call i64 @cx_read_bytes(@buffer, 4)\nreturn i64 %count\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    unsigned reads=0;
    HostIO host({},[&]{return Result<int>::success(reads++<2?255:-1);},0,8);
    auto result=Engine(input.program,{}, {},&host).run("entry");
    ASSERT_TRUE(result) << result.error.message;
    ASSERT_NE(scalar(result),nullptr); EXPECT_EQ(scalar(result)->bits,2u);
}
}
