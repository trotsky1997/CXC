// SPDX-License-Identifier: Apache-2.0
#include <array>
#include <algorithm>
#include <span>
#include <tuple>
#include <type_traits>
#include <utility>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
struct NoDefault { NoDefault()=delete; explicit NoDefault(int){} };
struct MoveOnly {
    int value;
    explicit MoveOnly(int x):value(x){}
    MoveOnly(const MoveOnly&)=delete;
    MoveOnly& operator=(const MoveOnly&)=delete;
    MoveOnly(MoveOnly&& other) noexcept:value(other.value){other.value=-1;}
    MoveOnly& operator=(MoveOnly&& other) noexcept {value=other.value;other.value=-1;return *this;}
};
constexpr bool constexpr_array() {
    std::array<int,3> a{1,2,3},b{4,5,6};
    a.swap(b);
    if(std::get<1>(a)!=5 || std::get<2>(b)!=3) return false;
    a.fill(9);
    const char text[]="CX";
    auto chars=std::to_array(text);
    return a.front()==9 && a.back()==9 && chars.size()==3 && chars[0]=='C' && chars[2]==0;
}
static_assert(constexpr_array());
static_assert(std::is_aggregate_v<std::array<int,3>>);
static_assert(std::tuple_size_v<std::array<long,3>> == 3);
static_assert(std::is_same_v<std::tuple_element_t<1,std::array<long,3>>,long>);
int main() {
    std::array<NoDefault,0> empty{};
    expect(empty.empty() && empty.size()==0 && empty.data()==nullptr && empty.begin()==empty.end());
    std::array inferred{3,1,2};
    static_assert(std::is_same_v<decltype(inferred),std::array<int,3>>);
    std::sort(inferred.begin(),inferred.end());
    expect(inferred==std::array<int,3>{1,2,3});
    auto& [first,second,third]=inferred;
    second=7;
    expect(first==1 && third==3 && std::get<1>(inferred)==7);
    expect(std::apply([](int a,int b,int c){return a+b+c;},inferred)==11);
    std::span<int> borrowed(inferred);
    borrowed[2]=9;
    expect(inferred.back()==9 && inferred.at(1)==7);
    expect(*inferred.rbegin()==9 && *(inferred.rend()-1)==1);
    expect((std::array<int,2>{1,2}<=>std::array<int,2>{1,3})<0);
    MoveOnly raw[]{MoveOnly(4),MoveOnly(8)};
    auto moved=std::to_array(std::move(raw));
    expect(moved[0].value==4 && moved[1].value==8 && raw[0].value==-1 && raw[1].value==-1);
    std::array<MoveOnly,2> other{MoveOnly(1),MoveOnly(2)};
    moved.swap(other);
    expect(moved[0].value==1 && other[1].value==8);
    auto owned=std::move(moved);
    expect(owned[0].value==1 && moved[0].value==-1);
    return finish();
}
