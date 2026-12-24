// SPDX-License-Identifier: Apache-2.0
#include <memory>
#include <vector>
#include <type_traits>
#include <utility>
#include <cstdint>
namespace {
int failures=0;
void expect(bool condition){if(!condition)++failures;}
struct value {
    inline static int live=0,copies_before_throw=-1;
    int number;
    explicit value(int n=0):number(n){++live;}
    value(const value& other):number(other.number){
#if defined(__cpp_exceptions)
        if(copies_before_throw==0)throw 41;
        if(copies_before_throw>0)--copies_before_throw;
#endif
        ++live;
    }
    value& operator=(const value&)=default;
    ~value()noexcept{--live;}
};
struct immovable {
    int number;
    explicit immovable(int n):number(n){}
    immovable(const immovable&)=delete;immovable(immovable&&)=delete;
};
struct alignas(64) aligned {int number;explicit aligned(int n):number(n){}};
static_assert(std::is_same_v<std::indirect<int>::allocator_type,std::allocator<int>>);
static_assert(std::is_same_v<decltype(*std::declval<const std::indirect<int>&>()),const int&>);
static_assert(!std::is_copy_constructible_v<std::indirect<immovable>>);
}
int main(){
    {
        std::indirect<value> original(std::in_place,7);
        auto copied=original;
        expect(value::live==2&&copied->number==7&&copied.get()!=original.get());
        copied->number=9;expect(original->number==7);
        auto* address=copied.get();auto moved=std::move(copied);
        expect(!copied&&copied.valueless_after_move()&&moved.get()==address&&value::live==2);
        copied.emplace(11);expect(copied->number==11&&value::live==3);
        copied=original;expect(copied->number==7&&copied.get()!=original.get()&&value::live==3);
#if defined(__cpp_exceptions)
        value::copies_before_throw=0;bool caught=false;
        try{moved=original;}catch(int code){caught=code==41;}
        value::copies_before_throw=-1;
        expect(caught&&moved->number==9&&value::live==3);
#endif
        copied.reset();expect(!copied&&value::live==2);
        copied.emplace(12);copied.swap(original);
        expect(original->number==12&&copied->number==7);
    }
    expect(value::live==0);
    std::indirect<int> initialized;expect(*initialized==0);
    initialized=13;expect(*initialized==13);
    auto another=std::move(initialized);initialized=21;
    expect(*another==13&&*initialized==21);
    std::indirect<immovable> fixed(std::in_place,3);
    auto* address=fixed.get();std::vector<std::indirect<immovable>> collection;
    collection.push_back(std::move(fixed));collection.emplace_back(std::in_place,5);
    expect(!fixed&&collection[0].get()==address&&collection[0]->number==3&&collection[1]->number==5);
    std::indirect<aligned> alignment(std::in_place,4);
    expect(reinterpret_cast<std::uintptr_t>(alignment.get())%64==0);
    return failures?1:0;
}
