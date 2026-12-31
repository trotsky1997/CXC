// SPDX-License-Identifier: Apache-2.0
#include <utility>
struct Box {int value;};
struct OnlyMove {
    int v;
    OnlyMove(int i):v(i){}
    OnlyMove(const OnlyMove&)=delete;
    OnlyMove(OnlyMove&& b):v(b.v){b.v=-1;}
};
struct To {
    int v;
    To(OnlyMove&& b):v(b.v){b.v=-1;}
};
int main() {
    Box a{1}, b{2};
    const Box* left=&a;
    const Box* right=&b;
    std::swap(left,right);
    if(left!=&b||right!=&a)return 1;
    std::swap(a,b);
    if(left->value!=1||right->value!=2)return 2;
    using Pair=std::pair<const Box*,const Box*>;
    const std::pair<Box*,Box*> values(&a,&b);
    Pair first=values;
    Pair empty=std::make_pair(nullptr,nullptr);
    Pair second=std::make_pair(&b,&a);
    if(first.first!=&a||first.second!=&b||second.first!=&b||second.second!=&a||empty.first||empty.second)return 3;
    std::pair<OnlyMove,int> input(33,4);
    std::pair<To,long> output=std::move(input);
    if(output.first.v!=33||output.second!=4||input.first.v!=-1)return 4;
    unsigned u=5,v=8;
    std::swap(u,v);
    if(u!=8||v!=5)return 5;
    auto field=std::pair{"name",&b};
    static_assert(__is_same(decltype(field),std::pair<const char*,Box*>));
    if(field.first[1]!='a'||field.second!=&b)return 6;
    return 42;
}
