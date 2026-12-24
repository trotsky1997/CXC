// SPDX-License-Identifier: Apache-2.0
#include <span>
#include <array>
#include <vector>
#include <ranges>
#include <algorithm>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
struct Base{int value;};
struct Derived:Base{int extra;};
constexpr bool constexpr_span(){
    int raw[]{1,2,3,4};
    std::span view(raw);
    static_assert(decltype(view)::extent==4);
    auto middle=view.subspan<1,2>();
    static_assert(decltype(middle)::extent==2);
    middle[0]=9;
    auto tail=view.last<2>();
    return view.size()==4 && raw[1]==9 && tail.front()==3 && view.first<2>().back()==9;
}
static_assert(constexpr_span());
static_assert(std::ranges::borrowed_range<std::span<int>>);
static_assert(std::ranges::view<std::span<int>>);
static_assert(std::ranges::contiguous_range<std::span<int>>);
static_assert(std::is_constructible_v<std::span<const int>,std::span<int>>);
static_assert(!std::is_constructible_v<std::span<int>,std::span<const int>>);
static_assert(!std::is_constructible_v<std::span<Base>,Derived*,std::size_t>);
static_assert(!std::is_constructible_v<std::span<int>,std::vector<int>&&>);
int main(){
    std::span<int> empty;
    expect(empty.empty() && empty.data()==nullptr && empty.begin()==empty.end());
    auto zero=empty.subspan(0,0);
    expect(zero.empty() && zero.data()==nullptr);
    std::span<int,0> fixed_empty;
    expect(fixed_empty.empty() && fixed_empty.size_bytes()==0);
    int raw[]{1,2,3,4};
    const std::span<int> mutable_elements(raw);
    mutable_elements[0]=8;
    expect(raw[0]==8 && mutable_elements.size_bytes()==sizeof(raw));
    std::span<int> pair(raw+1,raw+3);
    expect(pair.size()==2 && pair[0]==2 && pair.back()==3);
    std::span<int,2> fixed(pair);
    expect(fixed[1]==3);
    std::span<const int,2> readonly=fixed;
    expect(readonly.front()==2 && *readonly.rbegin()==3);
    expect(mutable_elements.subspan(4).empty());
    std::array<int,3> array{7,5,6};
    std::span array_view(array);
    static_assert(decltype(array_view)::extent==3);
    std::sort(array_view.begin(),array_view.end());
    expect(array[0]==5 && array[2]==7);
    std::vector<int> owner{2,4,6,8};
    std::span<int> borrowed(owner);
    borrowed.at(2)=10;
    expect(owner[2]==10);
    auto reversed=borrowed|std::views::reverse;
    expect(*reversed.begin()==8);
    auto collected=std::ranges::to<std::vector<int>>(borrowed|std::views::filter([](int n){return n>=6;}));
    expect(collected.size()==2 && collected[0]==10 && collected[1]==8);
    std::array<unsigned char,3> bytes{1,2,3};
    auto writable=std::as_writable_bytes(std::span(bytes));
    static_assert(decltype(writable)::extent==3);
    writable[1]=std::byte{9};
    expect(bytes[1]==9 && std::to_integer<unsigned>(std::as_bytes(std::span(bytes))[2])==3);
    return finish();
}
