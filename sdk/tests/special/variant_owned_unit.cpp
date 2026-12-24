// SPDX-License-Identifier: Apache-2.0
#include <variant>
#include <string>
#include <memory>
#include <type_traits>
#include <utility>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
struct Tracked{
    inline static int live=0,destroyed=0;
    int value;
    explicit Tracked(int n):value(n){++live;}
    Tracked(const Tracked& x):value(x.value){++live;}
    Tracked(Tracked&& x)noexcept:value(x.value){x.value=-1;++live;}
    Tracked& operator=(const Tracked& x){value=x.value;return *this;}
    Tracked& operator=(Tracked&& x)noexcept{value=x.value;x.value=-1;return *this;}
    ~Tracked(){--live;++destroyed;}
};
struct MoveOnly{
    int value;
    explicit MoveOnly(int n):value(n){}
    MoveOnly(const MoveOnly&)=delete;
    MoveOnly& operator=(const MoveOnly&)=delete;
    MoveOnly(MoveOnly&& x)noexcept:value(x.value){x.value=-1;}
    MoveOnly& operator=(MoveOnly&& x)noexcept{value=x.value;x.value=-1;return *this;}
};
struct Wrapper{int value;int doubled()const{return value*2;}};
struct DerivedVariant:std::variant<int,long>{using std::variant<int,long>::variant;};
constexpr bool constexpr_variant(){
    std::variant<int,long> value(std::in_place_index<1>,3L);
    if(std::get<1>(value)!=3)return false;
    value.emplace<0>(7);
    return value.index()==0 && std::visit([](auto n)->int{return int(n)+1;},value)==8;
}
static_assert(constexpr_variant());
static_assert(std::variant_size_v<std::variant<int,double>> == 2);
static_assert(std::is_same_v<std::variant_alternative_t<1,const std::variant<int,double>>,const double>);
static_assert(std::is_trivially_destructible_v<std::variant<int,double>>);
static_assert(std::is_trivially_copy_constructible_v<std::variant<int,double>>);
static_assert(!std::is_copy_constructible_v<std::variant<MoveOnly,int>>);
static_assert(!std::is_constructible_v<std::variant<int>,double>);
static_assert(!std::is_constructible_v<std::variant<int,int>,int>);
int main(){
    std::variant<int,double> defaulted;
    expect(defaulted.index()==0 && std::get<0>(defaulted)==0 && !defaulted.valueless_by_exception());
    defaulted=2.5;
    expect(std::holds_alternative<double>(defaulted) && std::get<double>(defaulted)==2.5);
    expect(std::get_if<int>(&defaulted)==nullptr && std::get_if<double>(&defaulted)!=nullptr);
    std::variant<int,double>* absent=nullptr;
    expect(std::get_if<0>(absent)==nullptr);
    std::variant<int,int> duplicate(std::in_place_index<1>,42);
    expect(duplicate.index()==1 && std::get<1>(duplicate)==42);
    {
        std::variant<Tracked,int> first(std::in_place_index<0>,5),second(first),third(std::in_place_index<1>,4);
        expect(Tracked::live==2);
        third=first;
        expect(Tracked::live==3 && std::get<0>(third).value==5);
        first.emplace<1>(7);
        expect(Tracked::live==2 && first.index()==1);
        second=first;
        expect(Tracked::live==1 && std::get<1>(second)==7);
        third.emplace<0>(8);
        expect(Tracked::live==1 && std::get<0>(third).value==8);
    }
    expect(Tracked::live==0 && Tracked::destroyed==4);
    std::variant<MoveOnly,int> owner(std::in_place_index<0>,9);
    auto moved=std::move(owner);
    expect(std::get<0>(owner).value==-1 && std::get<0>(moved).value==9);
    std::variant<MoveOnly,int> other(std::in_place_index<1>,12);
    moved.swap(other);
    expect(std::get<1>(moved)==12 && std::get<0>(other).value==9);
    std::variant<bool,std::string> text("CX");
    expect(text.index()==1 && std::get<1>(text)=="CX");
    std::variant<int,double> a=3,b=2.5;
    expect(std::visit([](auto x,auto y)->int{return int(x*2+y);},a,b)==8);
    expect(std::visit<double>([](auto x,auto y){return x+y;},a,b)==5.5);
    std::variant<int> reference=4;
    int& ref=std::visit([](int& n)->int&{return n;},reference);
    ref=11;
    expect(std::get<0>(reference)==11);
    int calls=0;
    std::visit<void>([&](auto){++calls;return 99;},a);
    expect(calls==1 && std::visit([]{return 5;})==5);
    std::variant<Wrapper> member(std::in_place_index<0>,Wrapper{6});
    expect(std::visit(&Wrapper::doubled,member)==12);
    std::variant<std::unique_ptr<int>,int> pointer(std::in_place_index<0>,new int(17));
    auto extracted=std::get<0>(std::move(pointer));
    expect(extracted && *extracted==17 && !std::get<0>(pointer) && pointer.index()==0);
    expect((std::variant<int,double>(1)<=>std::variant<int,double>(2))<0);
    expect(std::variant<int,double>(100)<std::variant<int,double>(0.5));
    DerivedVariant derived(std::in_place_index<1>,21L);
    expect(std::visit([](auto n)->int{return int(n)+1;},derived)==22);
    expect(std::monostate{}==std::monostate{});
    return finish();
}
