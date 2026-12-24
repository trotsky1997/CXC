// SPDX-License-Identifier: Apache-2.0
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
struct Argument{
    inline static int moves=0;
    Argument()noexcept=default;
    Argument(const Argument&)=delete;
    Argument(Argument&&)noexcept(false){++moves;}
};
struct All{
    int operator()(int n)const noexcept{return n+1;}
};
struct Lvalue{
    int operator()()&{return 3;}
};
struct Rvalue{
    std::unique_ptr<int> value;
    explicit Rvalue(int n):value(new int(n)){}
    int operator()()&&{auto owned=std::move(value);return *owned;}
};
struct Immovable{
    inline static int live=0;int value;
    explicit Immovable(int n):value(n){++live;}
    Immovable(const Immovable&)=delete;Immovable(Immovable&&)=delete;
    ~Immovable(){--live;}
    int operator()()const{return value;}
};
struct List{
    int value=0;
    List(std::initializer_list<int> list,int extra):value(extra){for(int n:list)value+=n;}
    int operator()()const{return value;}
};
static_assert(!std::is_copy_constructible_v<std::move_only_function<int()>>);
static_assert(std::is_nothrow_move_constructible_v<std::move_only_function<int()>>);
static_assert(std::is_constructible_v<std::move_only_function<int()&>,Lvalue>);
static_assert(!std::is_constructible_v<std::move_only_function<int()>,Lvalue>);
static_assert(std::is_constructible_v<std::move_only_function<int()&&>,Rvalue>);
static_assert(!std::is_constructible_v<std::move_only_function<int()>,Rvalue>);
static_assert(!std::is_constructible_v<std::move_only_function<int()noexcept>,decltype([]{return 1;})>);
static_assert(std::is_constructible_v<std::move_only_function<int(int)const&&noexcept>,All>);
static_assert(!std::is_constructible_v<std::move_only_function<const int&()>,decltype([]{return 1;})>);
int main(){
    std::move_only_function<int()> empty;
    expect(!empty && empty==nullptr && nullptr==empty);
    auto captured=[owner=std::unique_ptr<int>(new int(7))](int n)mutable{return *owner+=n;};
    std::move_only_function<int(int)> first(std::move(captured));
    expect(first(2)==9);
    auto second=std::move(first);
    expect(!first && second(1)==10);
    first.swap(second);
    expect(first(1)==11 && !second);
    first=nullptr;
    expect(!first);
    std::move_only_function<int()&> lvalue=Lvalue{};
    expect(lvalue()==3);
    std::move_only_function<int()&&> consuming=Rvalue(19);
    expect(std::move(consuming)()==19 && bool(consuming));
    const std::move_only_function<int(int)const> constant=All{};
    expect(constant(3)==4);
    const std::move_only_function<int(int)const&noexcept> const_lvalue=All{};
    expect(const_lvalue(4)==5);
    std::move_only_function<int(int)const&&noexcept> const_rvalue=All{};
    expect(std::move(const_rvalue)(5)==6);
    const std::move_only_function<int(int)const noexcept> const_nothrow=All{};
    expect(const_nothrow(9)==10);
    const std::move_only_function<int(int)const&> const_lvalue_throwable=All{};
    expect(const_lvalue_throwable(10)==11);
    std::move_only_function<int(int)const&&> const_rvalue_throwable=All{};
    expect(std::move(const_rvalue_throwable)(11)==12);
    int(*null_pointer)(int)=nullptr;
    std::move_only_function<int(int)> null_target(null_pointer);
    expect(!null_target);
    std::move_only_function<int(int)noexcept> nothrow=All{};
    static_assert(noexcept(nothrow(1)));
    expect(nothrow(6)==7);
    std::move_only_function<int(int)&noexcept> nothrow_lvalue=All{};
    expect(nothrow_lvalue(7)==8);
    std::move_only_function<int(int)&&noexcept> nothrow_rvalue=All{};
    expect(std::move(nothrow_rvalue)(8)==9);
    {
        std::move_only_function<int()> owner(std::in_place_type<Immovable>,23);
        expect(owner()==23 && Immovable::live==1);
        auto transfer=std::move(owner);
        expect(!owner && transfer()==23 && Immovable::live==1);
        transfer=nullptr;
        expect(Immovable::live==0);
    }
    std::move_only_function<int()> list(std::in_place_type<List>,{1,2,3},10);
    expect(list()==16);
    std::move_only_function<int()noexcept> source_empty;
    std::move_only_function<int()> converted_empty(std::move(source_empty));
    expect(!converted_empty);
    int reference=1;
    std::move_only_function<int&()> ref=[&]() -> int&{return reference;};
    ref()=5;
    expect(reference==5);
    std::move_only_function<void(Argument)noexcept> no_extra_move=[](const Argument&)noexcept{};
    no_extra_move(Argument{});
    expect(Argument::moves==0);
    int total=0;
    std::move_only_function<void(int)> discard=[&](int n){total+=n;return 99;};
    discard(4);
    expect(total==4);
    return finish();
}
