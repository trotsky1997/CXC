#include "test_support.hpp"
#include "heap_calls.hpp"

namespace cxc::interpret {
using namespace test;

TEST(InterpreterHeap, AllocationOwnershipAndInitialization) {
    Memory memory({32,8});
    HeapAllocations heap(memory);
    auto raw=heap.allocate(4); ASSERT_TRUE(raw); ASSERT_NE(raw->allocation,lowir::kNoId);
    EXPECT_FALSE(memory.load(*raw,K::I32));
    auto zero=heap.calloc(2,4); ASSERT_TRUE(zero); ASSERT_NE(zero->allocation,lowir::kNoId);
    auto value=memory.load(*zero,K::I32); ASSERT_TRUE(value); EXPECT_EQ(value->bits,0u);
    auto interior=memory.advance(*zero,1); ASSERT_TRUE(interior);
    EXPECT_FALSE(heap.release(*interior));
    auto other=memory.allocate(1); ASSERT_TRUE(other);
    EXPECT_FALSE(heap.release(*other));
    EXPECT_TRUE(heap.release(*raw)); EXPECT_FALSE(heap.release(*raw));
    EXPECT_TRUE(heap.release(Address{}));
    EXPECT_TRUE(heap.allocate(64)); EXPECT_EQ(heap.allocate(64)->allocation,lowir::kNoId);
    heap.clear();
    EXPECT_EQ(memory.live_bytes(),1u);
    EXPECT_TRUE(memory.release(*other));
}

TEST(InterpreterHeap, ReallocationPreservesInitializationAndPointerOwnership) {
    Memory memory({128,16});
    HeapAllocations heap(memory);
    auto original=heap.allocate(16); ASSERT_TRUE(original);
    auto target=heap.allocate(4); ASSERT_TRUE(target);
    ASSERT_TRUE(memory.store(*original,integer(K::I32,42)));
    auto cell=memory.advance(*original,8); ASSERT_TRUE(cell);
    ASSERT_TRUE(memory.store_pointer(*cell,*target));
    auto next=heap.reallocate(*original,24); ASSERT_TRUE(next); ASSERT_NE(next->allocation,lowir::kNoId);
    EXPECT_FALSE(memory.load(*original,K::I32));
    auto value=memory.load(*next,K::I32); ASSERT_TRUE(value); EXPECT_EQ(value->bits,42u);
    auto next_cell=memory.advance(*next,8); ASSERT_TRUE(next_cell);
    auto pointer=memory.load_pointer(*next_cell); ASSERT_TRUE(pointer);
    EXPECT_EQ(pointer->allocation,target->allocation);
    EXPECT_EQ(pointer->generation,target->generation);
    auto extension=memory.advance(*next,16); ASSERT_TRUE(extension);
    EXPECT_FALSE(memory.load(*extension,K::I32));
    auto failure=heap.reallocate(*next,128); ASSERT_TRUE(failure);
    EXPECT_EQ(failure->allocation,lowir::kNoId);
    EXPECT_TRUE(memory.load(*next,K::I32));
    EXPECT_FALSE(heap.reallocate(*original,8));
    auto zero=heap.reallocate(*next,0); ASSERT_TRUE(zero); EXPECT_EQ(zero->allocation,lowir::kNoId);
    EXPECT_FALSE(memory.load(*next,K::I32));
    auto fresh=heap.reallocate(Address{},8); ASSERT_TRUE(fresh); ASSERT_NE(fresh->allocation,lowir::kNoId);
    EXPECT_TRUE(heap.release(*fresh)); EXPECT_TRUE(heap.release(*target));
}

TEST(InterpreterHeap, ActualReallocExternalCall) {
    Parsed input(
        "declare function @malloc(%n : i64) -> ptr\n"
        "declare function @realloc(%p : ptr, %n : i64) -> ptr\n"
        "declare function @free(%p : ptr) -> void\n"
        "function @main() -> i64 {\nblock ^entry:\n"
        "%a = call ptr @malloc(8)\n"
        "store i64 42, %a\n"
        "%b = call ptr @realloc(%a, 16)\n"
        "%value = load i64 %b\n"
        "call void @free(%b)\n"
        "return i64 %value\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    Engine engine(input.program);
    auto result=engine.run("main"); ASSERT_TRUE(result) << result.error.message;
    ASSERT_NE(scalar(result),nullptr); EXPECT_EQ(signed_value(*scalar(result)),42);
}

TEST(InterpreterHeap, ActualExternalCallsUseOwnedInterpreterMemory) {
    Parsed input(
        "declare function @malloc(%n : i64) -> ptr\n"
        "declare function @calloc(%n : i64, %s : i64) -> ptr\n"
        "declare function @free(%p : ptr) -> void\n"
        "function @main() -> i64 {\nblock ^entry:\n"
        "%a = call ptr @malloc(8)\n"
        "%b = call ptr @calloc(1, 8)\n"
        "store i64 42, %a\n"
        "%v = load i64 %a\n"
        "%z = load i64 %b\n"
        "call void @free(%a)\n"
        "call void @free(%b)\n"
        "%r = binary add i64 %v, %z\nreturn i64 %r\n}\n");
    ASSERT_TRUE(input.read) << input.error;
    Engine engine(input.program);
    auto first=engine.run("main"); ASSERT_TRUE(first) << first.error.message;
    ASSERT_NE(scalar(first),nullptr); EXPECT_EQ(signed_value(*scalar(first)),42);
    auto next=engine.run("main"); ASSERT_TRUE(next) << next.error.message;
    EXPECT_EQ(signed_value(*scalar(next)),42);
}
}
