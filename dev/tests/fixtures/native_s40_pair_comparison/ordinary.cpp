// SPDX-License-Identifier: Apache-2.0
#include <cx/utility_core.hpp>
using Key = cx::rt::pair<unsigned long,unsigned long>;
constexpr Key a{0ul,~0ul}, b{1ul,0ul}, c{1ul,1ul};
static_assert(a < b && b < c && a < c);
static_assert(!(b < a) && !(c < c));
static_assert(a == a && !(b == c));
struct Observed {
    int value;
    int* visits;
    bool operator<(const Observed& x) const { ++*visits; return value < x.value; }
    bool operator==(const Observed& x) const { ++*visits; return value == x.value; }
};
struct Ordered {
    int rank;
    bool operator<(const Ordered& x) const { return rank/10 < x.rank/10; }
};
int main() {
    int visits=0;
    using Both=cx::rt::pair<int,Observed>;
    Both low{1,Observed{9,&visits}}, high{2,Observed{0,&visits}}, next{2,Observed{4,&visits}};
    if (!(low<high) || high<low || low==high || visits!=0) return 1;
    if (!(high<next) || visits!=1 || high==next || visits!=2) return 2;
    if (!(next==next) || visits!=3) return 3;
    cx::rt::pair<Ordered,int> first{Ordered{19},2}, second{Ordered{10},3};
    if (!(first<second) || second<first) return 4;
    return 42;
}
