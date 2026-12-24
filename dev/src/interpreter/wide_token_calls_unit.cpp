// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include "wide_token_calls.hpp"
#include <initializer_list>

namespace cxc::interpret {
using namespace test;
namespace {
Address wide_text(Memory& memory,std::initializer_list<std::uint32_t> units,unsigned bytes) {
    auto storage=memory.allocate(units.size()*bytes);
    EXPECT_TRUE(storage); if(!storage)return {};
    std::size_t index=0;
    for(auto value:units) {
        auto at=memory.advance(*storage,index++*bytes);
        EXPECT_TRUE(at); if(!at)return {};
        EXPECT_TRUE(memory.store(*at,integer(bytes==2?K::U16:K::U32,value)));
    }
    return *storage;
}
void same_address(Address a,Address b) {
    EXPECT_EQ(a.allocation,b.allocation); EXPECT_EQ(a.generation,b.generation); EXPECT_EQ(a.offset,b.offset);
}
}
TEST(InterpreterWideToken, CallerOwnedStateAndCodeUnitWidths) {
    for(unsigned bytes:{2u,4u}) {
        Memory memory({},bytes==2?4:8);
        auto text=wide_text(memory,{' ',0x3b1,' ',' ',0x3b2,0},bytes);
        auto delimiters=wide_text(memory,{' ',0},bytes);
        auto state=memory.allocate(memory.pointer_width()); ASSERT_TRUE(state);
        ASSERT_TRUE(memory.zero(*state,memory.pointer_width()));
        auto first=wide_wcstok(memory,text,delimiters,*state,bytes); ASSERT_TRUE(first);
        auto expected=memory.advance(text,bytes); ASSERT_TRUE(expected); same_address(*first,*expected);
        auto separator=memory.advance(text,2*bytes); ASSERT_TRUE(separator);
        auto nul=memory.load(*separator,bytes==2?K::U16:K::U32); ASSERT_TRUE(nul); EXPECT_EQ(nul->bits,0u);
        auto second=wide_wcstok(memory,Address{},delimiters,*state,bytes); ASSERT_TRUE(second);
        expected=memory.advance(text,4*bytes); ASSERT_TRUE(expected); same_address(*second,*expected);
        auto exhausted=wide_wcstok(memory,Address{},delimiters,*state,bytes); ASSERT_TRUE(exhausted);
        EXPECT_EQ(exhausted->allocation,lowir::kNoId);
    }
}
TEST(InterpreterWideToken, IndependentScansAndEmptyDelimiterSet) {
    Memory memory;
    auto a=wide_text(memory,{'a',':','b',0},4),b=wide_text(memory,{'x',':','y',0},4);
    auto delimiters=wide_text(memory,{':',0},4),empty=wide_text(memory,{0},4);
    auto state_a=memory.allocate(8),state_b=memory.allocate(8); ASSERT_TRUE(state_a&&state_b);
    auto first=wide_wcstok(memory,a,delimiters,*state_a,4); ASSERT_TRUE(first); same_address(*first,a);
    auto other=wide_wcstok(memory,b,empty,*state_b,4); ASSERT_TRUE(other); same_address(*other,b);
    auto second=wide_wcstok(memory,Address{},delimiters,*state_a,4); ASSERT_TRUE(second);
    auto expected=memory.advance(a,8); ASSERT_TRUE(expected); same_address(*second,*expected);
    auto done=wide_wcstok(memory,Address{},empty,*state_b,4); ASSERT_TRUE(done);
    EXPECT_EQ(done->allocation,lowir::kNoId);
}
TEST(InterpreterWideToken, NonAsciiDelimiterAndInvalidStateAreExplicit) {
    Memory memory;
    auto text=wide_text(memory,{'a',0x3bb,'b',0},4),delimiters=wide_text(memory,{0x3bb,0},4);
    auto state=memory.allocate(8); ASSERT_TRUE(state);
    EXPECT_FALSE(wide_wcstok(memory,Address{},delimiters,*state,4)); // No saved pointer initialization.
    EXPECT_FALSE(wide_wcstok(memory,text,delimiters,Address{},4));
    EXPECT_FALSE(wide_wcstok(memory,text,delimiters,*state,1));
    auto token=wide_wcstok(memory,text,delimiters,*state,4); ASSERT_TRUE(token);
    ASSERT_TRUE(memory.release(text));
    auto stale=wide_wcstok(memory,Address{},delimiters,*state,4);
    ASSERT_FALSE(stale); EXPECT_EQ(stale.error.code,ErrorCode::invalid_address);
}
TEST(InterpreterWideToken, NormalEngineWcstokUsesSymbolicPointerCell) {
    Parsed input(
        "global @text : i64 = 97\n"
        "global @delimiters : i64 = zero\n"
        "global @state : ptr = zero\n"
        "declare function @wcstok(%text : ptr, %delimiters : ptr, %state : ptr) -> ptr\n"
        "function @entry() -> i32 {\nblock ^entry:\n"
        "%token = call ptr @wcstok(@text, @delimiters, @state)\n"
        "%first = load i32 %token\nreturn i32 %first\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    auto result=Engine(input.program).run("entry");
    ASSERT_TRUE(result) << result.error.message;
    ASSERT_NE(scalar(result),nullptr); EXPECT_EQ(scalar(result)->bits,97u);
}
}
