// SPDX-License-Identifier: Apache-2.0
#include <unordered_set>
#include <string_view>
#include <array>
#include <ranges>
#include <type_traits>
#include <utility>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::string_view_literals;
struct Collision{
    std::size_t operator()(int)const noexcept{return 0;}
};
static_assert(std::is_const_v<std::remove_reference_t<decltype(*std::declval<std::unordered_set<int>&>().begin())>>);
static_assert(std::ranges::forward_range<std::unordered_set<int>>);
int main(){
    std::unordered_set<int,Collision> values;
    values.reserve(16);
    expect(values.insert(1).second && values.insert(2).second && values.insert(3).second);
    expect(!values.insert(2).second && values.size()==3);
    expect(values.contains(2) && values.count(4)==0);
    auto survivor=values.find(1);
    auto erased=values.find(2);auto expected_next=erased;++expected_next;
    auto next=values.erase(erased);
    expect(next==expected_next && *survivor==1 && !values.contains(2));
    const int* stable=std::addressof(*survivor);
    values.rehash(64);
    expect(*stable==1 && std::addressof(*values.find(1))==stable);
    std::size_t visited=0;
    for(std::size_t index=0;index<values.bucket_count();++index)
        for(auto it=values.begin(index);it!=values.end(index);++it)++visited;
    expect(visited==values.size());
    auto across=values.find(1);
    std::unordered_set<int,Collision> other{7};
    values.swap(other);
    expect(*across==1 && other.contains(3));
    auto moved=std::move(other);
    expect(other.empty() && *across==1 && moved.size()==2);
    auto copied=moved;
    expect(copied==moved);
    std::array<int,4> input{1,2,2,4};
    std::unordered_set<int> from_range(std::from_range,input);
    expect(from_range.size()==3 && from_range.contains(4));
    auto collected=std::ranges::to<std::unordered_set<int>>(std::views::iota(0,5));
    expect(collected.size()==5 && collected.contains(3));
    expect(std::erase_if(collected,[](int n){return n%2==0;})==3 && collected.size()==2);
    std::unordered_set<std::string_view> text{"alpha"sv,"beta"sv,"alpha"sv};
    expect(text.size()==2 && text.contains("beta"sv));
    std::unordered_set<int>::iterator retained;
    {
        std::unordered_set<int> owner{9};
        retained=owner.begin();
    }
    retained={};
    return finish();
}
