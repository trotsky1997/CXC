// SPDX-License-Identifier: Apache-2.0
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
struct Counter{
    inline static int live=0;
    int value;
    explicit Counter(int n):value(n){++live;}
    Counter(const Counter& n):value(n.value){++live;}
    Counter(Counter&& n)noexcept:value(n.value){n.value=-1;++live;}
    ~Counter(){--live;}
    int operator()(int step){return value+=step;}
};
struct Item{int value;int add(int n){return value+=n;}};
struct MoveOnly{
    std::unique_ptr<int> value;
    explicit MoveOnly(int n):value(new int(n)){}
    MoveOnly(MoveOnly&&)=default;
    MoveOnly(const MoveOnly&)=delete;
    int operator()(){return *value;}
};
static int doubled(int n)noexcept{return n*2;}
static_assert(!std::is_constructible_v<std::function<int()>,MoveOnly>);
static_assert(!std::is_constructible_v<std::function<const int&()>,decltype([]{return 1;})>);
int main(){
    std::function<int(int)> empty;
    expect(!empty && empty==nullptr && nullptr==empty);
    int(*null_function)(int)=nullptr;
    std::function<int(int)> null(null_function);
    expect(!null);
    int(Item::*null_member)(int)=nullptr;
    std::function<int(Item&,int)> null_method(null_member);
    expect(!null_method);
    {
        std::function<int(int)> first=Counter(2);
        expect(Counter::live==1 && first(3)==5);
        auto second=first;
        expect(Counter::live==2 && second(1)==6 && first(1)==6);
        const auto& constant=first;
        expect(constant(1)==7);
        expect(first.target<Counter>() && first.target<Counter>()->value==7);
        expect(first.target<const Counter>() && first.target<int>()==nullptr);
        auto moved=std::move(first);
        expect(!first && moved(1)==8 && Counter::live==2);
        second=nullptr;
        expect(Counter::live==1);
        empty.swap(moved);
        expect(empty(1)==9 && !moved);
        empty=nullptr;
        expect(Counter::live==0);
    }
    {
        Counter borrowed(10);
        std::function<int(int)> first=std::ref(borrowed),second=first;
        expect(first(1)==11 && second(2)==13 && Counter::live==1);
        expect(first.target<std::reference_wrapper<Counter>>()!=nullptr);
    }
    expect(Counter::live==0);
    std::function pointer(&doubled);
    static_assert(std::is_same_v<decltype(pointer),std::function<int(int)>>);
    expect(pointer(4)==8);
    auto lambda=[](int n){return n+3;};
    std::function deduced(lambda);
    static_assert(std::is_same_v<decltype(deduced),std::function<int(int)>>);
    expect(deduced(2)==5);
    Item item{4};
    std::function<int(Item&,int)> method=&Item::add;
    expect(method(item,3)==7);
    std::function<int&(Item&)> member=&Item::value;
    member(item)=12;
    expect(item.value==12);
    int total=0;
    std::function<void(int)> discards=[&](int n){total+=n;return 99;};
    discards(3);
    expect(total==3);
    int reference_value=17;
    std::function<int&()> reference=[&]() -> int& {return reference_value;};
    reference()=19;
    expect(reference_value==19);
    std::function<int(int)> empty_source;
    std::function<long(short)> empty_converted(empty_source);
    expect(!empty_converted);
    std::function<long(short)> converted(pointer);
    expect(converted(6)==12);
    auto copied=converted;
    converted=converted;
    expect(copied(7)==14 && converted(8)==16);
    return finish();
}
