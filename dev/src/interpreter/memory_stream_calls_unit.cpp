// SPDX-License-Identifier: Apache-2.0
#include "test_support.hpp"
#include "memory_stream_calls.hpp"
#include <array>
#include <limits>

namespace cxc::interpret {
using namespace test;
TEST(InterpreterMemoryStreams, OwnsBytesAndSupportsEofOverwriteAndSeekHoles) {
    Memory memory;
    MemoryStreamCalls streams(memory,{2,12});
    auto source=memory.allocate(4),dest=memory.allocate(12); ASSERT_TRUE(source&&dest);
    const std::array<std::uint8_t,4> initial{10,20,30,40};
    ASSERT_TRUE(memory.write_bytes(*source,initial));
    auto handle=streams.open(*source,4,1); ASSERT_TRUE(handle);
    ASSERT_TRUE(memory.zero(*source,4)); // Open took an owning copy.
    auto first=streams.read(*handle,*dest,2); ASSERT_TRUE(first); EXPECT_EQ(*first,2u);
    auto byte=memory.load(*dest,K::U8); ASSERT_TRUE(byte); EXPECT_EQ(byte->bits,10u);
    ASSERT_TRUE(streams.seek(*handle,-1,1));
    const std::array<std::uint8_t,2> replacement{99,88};
    ASSERT_TRUE(memory.write_bytes(*source,replacement));
    ASSERT_TRUE(streams.write(*handle,*source,2));
    auto position=streams.seek(*handle,2,2); ASSERT_TRUE(position); EXPECT_EQ(*position,6u);
    ASSERT_TRUE(streams.write(*handle,*source,1));
    EXPECT_EQ(streams.live_bytes(),7u);
    ASSERT_TRUE(streams.seek(*handle,0,0));
    auto count=streams.read(*handle,*dest,12); ASSERT_TRUE(count); EXPECT_EQ(*count,7u);
    const std::array<std::uint8_t,7> expected{10,99,88,40,0,0,99};
    for(std::size_t i=0;i<expected.size();++i) {
        auto at=memory.advance(*dest,i); ASSERT_TRUE(at);
        auto value=memory.load(*at,K::U8); ASSERT_TRUE(value); EXPECT_EQ(value->bits,expected[i]);
    }
    auto eof=streams.read(*handle,Address{},100); ASSERT_TRUE(eof); EXPECT_EQ(*eof,0u);
    EXPECT_FALSE(streams.seek(*handle,std::numeric_limits<std::int64_t>::min(),1));
    position=streams.tell(*handle); ASSERT_TRUE(position); EXPECT_EQ(*position,7u);
    ASSERT_TRUE(streams.close(*handle)); EXPECT_EQ(streams.live_bytes(),0u);
    EXPECT_FALSE(streams.tell(*handle)); EXPECT_FALSE(streams.close(*handle));
}
TEST(InterpreterMemoryStreams, FailedWritesAndReadsDoNotCommitState) {
    Memory memory;
    MemoryStreamCalls streams(memory,{2,6});
    auto source=memory.allocate(3),bad=memory.allocate(3),dest=memory.allocate(1);
    ASSERT_TRUE(source&&bad&&dest); ASSERT_TRUE(memory.zero(*source,3));
    auto handle=streams.open(*source,3,1); ASSERT_TRUE(handle);
    EXPECT_FALSE(streams.write(*handle,*bad,3)); // Uninitialized source.
    auto position=streams.tell(*handle); ASSERT_TRUE(position); EXPECT_EQ(*position,0u);
    EXPECT_EQ(streams.live_bytes(),3u);
    EXPECT_FALSE(streams.read(*handle,*dest,3)); // Full destination must fit.
    position=streams.tell(*handle); ASSERT_TRUE(position); EXPECT_EQ(*position,0u);
    ASSERT_TRUE(streams.seek(*handle,6,0));
    auto over=streams.write(*handle,*source,1); ASSERT_FALSE(over);
    EXPECT_EQ(over.error.code,ErrorCode::limit); EXPECT_EQ(streams.live_bytes(),3u);
    auto readonly=streams.open(*source,3,0); ASSERT_TRUE(readonly);
    EXPECT_FALSE(streams.write(*readonly,*source,1));
    EXPECT_FALSE(streams.open(Address{},0,1)); // Handle count budget.
    streams.clear(); EXPECT_EQ(streams.live_bytes(),0u); EXPECT_EQ(streams.live_streams(),0u);
    auto fresh=streams.open(Address{},0,1); ASSERT_TRUE(fresh); EXPECT_GT(*fresh,*readonly);
    EXPECT_FALSE(streams.tell(*handle));
}
TEST(InterpreterMemoryStreams, AdapterUsesI64BitPatternsAndExactArgumentKinds) {
    Memory memory({},4); // Handle/count ABI remains uint64 on 32-bit targets.
    MemoryStreamCalls streams(memory);
    auto source=memory.allocate(4),dest=memory.allocate(4); ASSERT_TRUE(source&&dest);
    ASSERT_TRUE(memory.zero(*source,4));
    auto opened=streams.call("cx_memory_stream_open",{*source,integer(K::I64,4),integer(K::I32,1)});
    ASSERT_TRUE(opened) << opened.error.message;
    auto handle=std::get_if<Scalar>(&*opened); ASSERT_NE(handle,nullptr); EXPECT_EQ(handle->kind,K::I64);
    auto read=streams.call("cx_memory_stream_read",{*handle,*dest,integer(K::I64,2)});
    ASSERT_TRUE(read); EXPECT_EQ(std::get<Scalar>(*read).bits,2u);
    auto seek=streams.call("cx_memory_stream_seek",{*handle,integer(K::I64,~std::uint64_t{0}),integer(K::I32,1)});
    ASSERT_TRUE(seek); EXPECT_EQ(std::get<Scalar>(*seek).bits,1u);
    EXPECT_FALSE(streams.call("cx_memory_stream_seek",{*handle,integer(K::I32,0),integer(K::I32,0)}));
    EXPECT_FALSE(streams.call("cx_memory_stream_read",{*handle,integer(K::I64,0),integer(K::I64,1)}));
    auto close=streams.call("cx_memory_stream_close",{*handle});
    ASSERT_TRUE(close); EXPECT_EQ(std::get<Scalar>(*close).kind,K::I32);
    auto stale=streams.call("cx_memory_stream_tell",{*handle});
    ASSERT_FALSE(stale); EXPECT_EQ(stale.error.code,ErrorCode::invalid_address);
}
TEST(InterpreterMemoryStreams, EngineOwnsStreamsUntilExecutionEnds) {
    Parsed input(
        "global @data : i64 = 42\n"
        "declare function @cx_memory_stream_open(%p : ptr, %n : i64, %mode : i32) -> i64\n"
        "declare function @cx_memory_stream_tell(%h : i64) -> i64\n"
        "function @make() -> i64 {\nblock ^entry:\n"
        "%h = call i64 @cx_memory_stream_open(@data, 8, 0)\n"
        "%pos = call i64 @cx_memory_stream_tell(%h)\nreturn i64 %h\n}\n"
        "function @use(%h : i64) -> i64 {\nblock ^entry:\n"
        "%pos = call i64 @cx_memory_stream_tell(%h)\nreturn i64 %pos\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    Engine engine(input.program);
    auto created=engine.run("make"); ASSERT_TRUE(created) << created.error.message;
    ASSERT_NE(scalar(created),nullptr); EXPECT_NE(scalar(created)->bits,0u);
    auto stale=engine.run("use",{*scalar(created)});
    ASSERT_FALSE(stale); EXPECT_EQ(stale.error.code,ErrorCode::invalid_address);
}
}
