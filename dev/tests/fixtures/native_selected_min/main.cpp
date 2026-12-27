// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <type_traits>
#include <cstddef>
using std::size_t;
static_assert(std::min(2,5)==2);
static_assert(std::min(5,2)==2);
static_assert(std::min(2,2)==2);
static_assert(std::min(-3,2)==-3);
static_assert(std::min(0u,1u)==0u);
static_assert(std::min(1.0,2.0)==1.0);
static_assert(std::is_same<decltype(std::min(1,2)),const int&>::value);
constexpr int x=7,y=7;
static_assert(&std::min(x,y)==&x);
struct StyleCase { unsigned maximum_blank_lines; };
// Exact current formatter calculation when its guarded breaks>1 branch
// executes: no reference retained after the temporary full-expression.
constexpr size_t formatter_blanks(size_t breaks,StyleCase style) {
    const auto blanks=std::min(breaks-1,static_cast<size_t>(style.maximum_blank_lines));
    return blanks;
}
static_assert(formatter_blanks(2,{0})==0);
static_assert(formatter_blanks(2,{1})==1);
static_assert(formatter_blanks(2,{5})==1);
static_assert(formatter_blanks(9,{3})==3);
static_assert(formatter_blanks(9,{9})==8);
int comparisons=0,lhs_id=0,rhs_id=0;
struct Item { int value;int identity; };
bool operator<(const Item& lhs,const Item& rhs) {
    ++comparisons;lhs_id=lhs.identity;rhs_id=rhs.identity;
    return lhs.value<rhs.value;
}
int main(int argc,char**) {
    Item a{19,1},b{23,2},equal{19,3};
    const Item& first=std::min(a,b);
    if(&first!=&a||comparisons!=1||lhs_id!=2||rhs_id!=1)return 1;
    const Item& second=std::min(b,a);
    if(&second!=&a||comparisons!=2||lhs_id!=1||rhs_id!=2)return 2;
    const Item& tie=std::min(a,equal);
    if(&tie!=&a||comparisons!=3||lhs_id!=3||rhs_id!=1)return 3;
    const auto copy=std::min(Item{23,4},Item{19,5});
    if(copy.value!=19||copy.identity!=5||comparisons!=4||lhs_id!=5||rhs_id!=4)return 4;
    size_t breaks=static_cast<size_t>(argc)+1;
    if(formatter_blanks(breaks,{0})!=0||formatter_blanks(breaks,{8})!=1||
       formatter_blanks(8,{2})!=2||formatter_blanks(8,{10})!=7)return 5;
    int live=23,other=24;
    const int& chosen=std::min(live,other);
    live=19;
    if(&chosen!=&live||chosen!=19)return 6;
    return chosen+b.value;
}
