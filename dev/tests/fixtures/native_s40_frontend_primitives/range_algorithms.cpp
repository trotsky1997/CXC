// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <vector>
#include <set>
#include <span>
#include <string>

struct Item {int id;bool flagged;};
int main(){
    namespace r=std::ranges;
    std::vector<Item> items{{3,false},{1,true},{2,true}};
    auto found=r::find(items,1,&Item::id);
    if(found!=items.begin()+1||!r::any_of(items,&Item::flagged))return 1;
    if(r::count(items,true,&Item::flagged)!=2||r::all_of(items,&Item::flagged))return 2;
    if(r::sort(items,{},&Item::id)!=items.end()||items[0].id!=1||items[2].id!=3)return 3;
    if(r::reverse(items)!=items.end()||items[0].id!=3)return 4;
    auto second=r::find_if(items,[](const Item& x){return x.id==2;});
    if(second!=items.begin()+1)return 5;
    int a[]={3,1,2},out[3]={};
    auto copied=r::transform(a,out,[](int x){return x+1;});
    if(copied.in!=a+3||copied.out!=out+3||out[0]!=4||out[1]!=2||out[2]!=3)return 6;
    if(r::find(std::span<int>(a),1)!=a+1)return 7;
    static_assert(__is_same(decltype(r::find(std::vector<int>{},9)),r::dangling));
    std::set<std::string> words{"a","b"};
    int calls=0;
    if(!r::any_of(words,[&](const auto& x){++calls;return x=="a";})||calls!=1)return 8;
    if(!r::none_of(words,[](const auto& x){return x.empty();}))return 9;
    std::vector<int> empty;
    if(!r::all_of(empty,[](int){return false;})||r::find(empty,1)!=empty.end())return 10;
    int lo=0,hi=15,same=15;
    if(&std::clamp(same,lo,hi)!=&same || &std::clamp(-1,lo,hi)!=&lo ||
       &std::clamp(16,lo,hi)!=&hi)return 11;
    if(std::clamp(3,hi,lo,[](int a,int b){return a>b;})!=3)return 12;
    int* nil=nullptr;
    if(std::fill_n(nil,-1,9)!=nil || std::fill_n(nil,0u,7)!=nil)return 13;
    if(std::fill_n(a,2u,5)!=a+2||a[0]!=5||a[1]!=5||a[2]!=2)return 14;
    return 42;
}
