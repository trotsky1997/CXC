// SPDX-License-Identifier: Apache-2.0
#include <iterator>
#include <utility>
#include <vector>
struct OnlyMove {
    int value;
    explicit OnlyMove(int n) noexcept : value(n) {}
    OnlyMove(const OnlyMove&)=delete;
    OnlyMove(OnlyMove&& other) noexcept : value(other.value) {other.value=-1;}
};
struct Owner { std::vector<OnlyMove> items; };
int main() {
    OnlyMove* p=nullptr;
    auto empty=std::make_move_iterator(p);
    if((empty+0).base()||empty-empty||std::distance(empty,empty))return 1;
    std::vector<OnlyMove> src;
    for(int n=1;n<=4;++n)src.emplace_back(n);
    auto first=std::make_move_iterator(src.begin()),last=std::make_move_iterator(src.end());
    static_assert(__is_same(decltype(*first),OnlyMove&&));
    const auto& view=src;
    static_assert(__is_same(decltype(*std::make_move_iterator(view.begin())),const OnlyMove&&));
    if(last-first!=4||first[2].value!=3||(1+first)->value!=2||first>=last)return 2;
    if(std::prev(last)->value!=4||std::next(first)->value!=2||first.base()!=src.begin())return 3;
    Owner one,two;
    one.items.emplace_back(0);
    one.items.emplace_back(5);
    auto inserted=one.items.insert(one.items.begin()+1,first,last);
    if(inserted!=one.items.begin()+1||one.items.size()!=6||src.size()!=4)return 4;
    for(int i=0;i<6;++i)if(one.items[i].value!=i)return 5;
    for(const auto& x:src)if(x.value!=-1)return 6;
    std::swap(one,two);
    if(!one.items.empty()||two.items.size()!=6||two.items[3].value!=3)return 7;
    return 42;
}
