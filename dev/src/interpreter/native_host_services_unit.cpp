#include "math_round_calls.hpp"
#include "math_trig_calls.hpp"
#include "string_case_calls.hpp"
#include "wide_memory_calls.hpp"
#include "numeric_scan_calls.hpp"
#include "repl_bookmarks.hpp"
#include <gtest/gtest.h>
#include <array>
using namespace cxc::interpret;
TEST(NativeHostServices,Math) {
    using K=lowir::TypeKind;
    lowir::Signature signature{};signature.parameter_count=1;signature.result=lowir::Type::scalar(K::F64);
    lowir::Parameter parameter{};parameter.type=signature.result;
    auto input=make_float(K::F64,-1.25);ASSERT_TRUE(input);
    auto result=math_round_call("floor",signature,{parameter},{RuntimeValue{*input}});
    ASSERT_TRUE(result);EXPECT_DOUBLE_EQ(float_value(std::get<Scalar>(*result)),-2);
    input=make_float(K::F64,0);ASSERT_TRUE(input);
    result=math_trig_call(TrigMathFunction::Tan,"tan",signature,{parameter},{RuntimeValue{*input}});
    ASSERT_TRUE(result);EXPECT_DOUBLE_EQ(float_value(std::get<Scalar>(*result)),0);
}
TEST(NativeHostServices,MemoryAndScan) {
    Memory memory;auto a=memory.allocate(8),b=memory.allocate(8);ASSERT_TRUE(a&&b);
    std::array<std::uint8_t,4> x{'A','b',0,0},y{'a','B',0,0};
    ASSERT_TRUE(memory.write_bytes(*a,x));ASSERT_TRUE(memory.write_bytes(*b,y));
    auto compared=string_strcasecmp(memory,*a,*b);ASSERT_TRUE(compared);EXPECT_EQ(*compared,0);
    ASSERT_TRUE(wide_memory_set(memory,*a,'Q',2,2));
    ASSERT_TRUE(wide_memory_copy(memory,*b,*a,2,2));
    auto wide=wide_memory_compare(memory,*a,*b,2,2);ASSERT_TRUE(wide);EXPECT_EQ(*wide,0);
    std::array<std::uint8_t,4> number{'-','2','0',0};ASSERT_TRUE(memory.write_bytes(*a,number));
    auto parsed=number_strtoimax(memory,*a,10,64);ASSERT_TRUE(parsed);EXPECT_EQ(static_cast<std::int64_t>(parsed->bits),-20);
}
TEST(NativeHostServices,BookmarksOwnReplayText) {
    ReplHistory history(4,128);ASSERT_TRUE(history.append("int x = 1;"));
    ReplBookmarks bookmarks;EXPECT_EQ(bookmarks.save("demo",history),ReplBookmarkSaveResult::saved);
    history.clear();auto plan=bookmarks.restore("demo");ASSERT_TRUE(plan);
    ASSERT_EQ(plan->commands.size(),1u);EXPECT_EQ(plan->commands[0],"int x = 1;");
}
