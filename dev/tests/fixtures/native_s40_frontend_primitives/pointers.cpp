// SPDX-License-Identifier: Apache-2.0
#include <functional>
#include <map>
#include <cstdint>
#include <utility>
struct Key {int value;};
struct Forward;
int main() {
    std::less<const Forward*> opaque;
    if(opaque(nullptr,nullptr))return 1;
    Key single{3},values[3]{{2},{4},{6}};
    const Key* keys[]={&single,values,values+1,values+2,nullptr};
    std::less<const Key*> compare;
    std::greater<const Key*> reverse;
    std::less<const void*> generic;
    std::map<const Key*,int> index;
    for(int i=0;i<5;++i) {
        for(int j=0;j<5;++j) {
            bool expected=reinterpret_cast<std::uintptr_t>(keys[i])<reinterpret_cast<std::uintptr_t>(keys[j]);
            if(compare(keys[i],keys[j])!=expected||generic(keys[i],keys[j])!=expected||
               reverse(keys[j],keys[i])!=expected)return 2;
        }
        index[keys[i]]=i;
    }
    if(index.size()!=5||!compare(values,values+1)||compare(values+2,values))return 3;
    index[&single]=99;
    if(index.size()!=5||index[&single]!=99||index[nullptr]!=4)return 4;
    const Key* previous=nullptr;
    int count=0;
    for(auto& entry:index) {
        if(count&&!compare(previous,entry.first))return 5;
        previous=entry.first;
        ++count;
    }
    using Pair=std::pair<unsigned,unsigned>;
    std::greater<Pair> later;
    Pair p{1,2}, q{1,3}, r{2,0};
    if(!later(r,q)||!later(q,p)||later(p,q)||later(q,q)||!std::greater<int>{}(1,-1))return 7;
    return count==5?42:6;
}
