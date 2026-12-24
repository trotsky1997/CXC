// SPDX-License-Identifier: Apache-2.0
#include <deque>
#include <array>
#include <ranges>
#include <algorithm>
#include <type_traits>
#include <utility>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
struct Immovable{
    inline static int live=0;
    int value;
    explicit Immovable(int n):value(n){++live;}
    Immovable(const Immovable&)=delete;
    Immovable(Immovable&&)=delete;
    ~Immovable(){--live;}
};
struct Tracked{
    inline static int live=0;
    int value;
    explicit Tracked(int n):value(n){++live;}
    Tracked(const Tracked& n):value(n.value){++live;}
    Tracked(Tracked&& n)noexcept:value(n.value){n.value=-1;++live;}
    Tracked& operator=(const Tracked&)=default;
    ~Tracked(){--live;}
};
static_assert(std::ranges::random_access_range<std::deque<int>>);
static_assert(!std::ranges::contiguous_range<std::deque<int>>);
static_assert(!std::is_copy_constructible_v<std::deque<Immovable>>);
int main(){
    std::deque<int> sequence{1,2,3};
    int* stable=std::addressof(sequence[1]);
    for(int n=0;n<80;++n){sequence.push_back(n+10);sequence.push_front(-n-1);}
    expect(*stable==2 && sequence.front()==-80 && sequence.back()==89);
    sequence.push_front(sequence.back());
    expect(sequence.front()==89 && *stable==2);
    sequence.clear();
    expect(sequence.empty() && sequence.begin()==sequence.end());
    sequence.assign({1,2,3,4});
    auto surviving=sequence.begin()+2;
    auto old_end=sequence.end();
    sequence.pop_front();
    expect(*surviving==3 && old_end==sequence.end() && sequence.front()==2);
    sequence.pop_back();
    expect(*surviving==3 && sequence.back()==3);
    auto across=sequence.begin();
    std::deque<int> other{9};
    sequence.swap(other);
    expect(*across==2 && sequence.front()==9 && other.front()==2);
    std::deque<int> moved(std::move(other));
    expect(other.empty() && *across==2 && moved.size()==2);
    other=std::move(moved);
    expect(moved.empty() && *across==2 && other.back()==3);
    std::deque<int> edits{0,1,2,3,4,5};
    auto preserved=edits.begin()+3;
    auto erased=edits.erase(edits.cbegin(),edits.cbegin()+2);
    expect(*erased==2 && *preserved==3 && edits.size()==4);
    auto inserted=edits.emplace(edits.cbegin()+1,99);
    expect(*inserted==99 && edits[2]==3);
    auto next=edits.erase(inserted);
    expect(*next==3 && edits.size()==4);
    edits.insert(edits.cbegin()+1,2,8);
    expect(edits[1]==8 && edits[2]==8 && edits.size()==6);
    expect(std::erase(edits,8)==2 && edits.size()==4);
    expect(std::erase_if(edits,[](int n){return n%2==0;})==2 && edits==std::deque<int>{3,5});
    edits.resize(4,7);
    expect(edits.back()==7 && edits.size()==4);
    edits.resize(1);
    expect(edits.front()==3);
    std::array<int,2> prefix{1,2},suffix{8,9};
    edits.prepend_range(prefix);edits.append_range(suffix);
    expect(edits==std::deque<int>{1,2,3,8,9});
    auto collected=std::ranges::to<std::deque<int>>(std::views::iota(1,5));
    expect(collected==std::deque<int>{1,2,3,4});
    collected.push_front(7);collected.push_back(0);
    std::sort(collected.begin(),collected.end());
    expect(collected.front()==0 && collected.back()==7 && collected.end()-collected.begin()==6);
    auto copy=collected;
    collected.shrink_to_fit();
    expect(copy==collected);
    {
        std::deque<Immovable> values;
        auto* first=std::addressof(values.emplace_back(1));
        values.emplace_front(2);
        for(int n=0;n<24;++n)values.emplace_back(n+3);
        expect(first->value==1 && Immovable::live==26);
        auto transfer=std::move(values);
        expect(values.empty() && first->value==1 && transfer.size()==26);
        transfer.pop_front();transfer.pop_back();
        expect(Immovable::live==24);
        transfer.clear();
        expect(Immovable::live==0);
    }
    std::deque<Tracked>::iterator retained;
    {
        std::deque<Tracked> owner;
        owner.emplace_back(1);owner.emplace_front(2);
        retained=owner.begin();
        expect(Tracked::live==2);
    }
    expect(Tracked::live==0);
    retained={};
    return finish();
}
