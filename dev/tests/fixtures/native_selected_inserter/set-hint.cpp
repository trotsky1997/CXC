// SPDX-License-Identifier: Apache-2.0
#include <iterator>
#include <set>
int main(){
    std::set<int> owner;
    auto out=std::inserter(owner,owner.begin());
    const int one=1;
    *out=one;
    *out=3;
    *out=2;
    *out=1;
    if(owner.size()!=3 || owner.insert(owner.end(),one)!=owner.begin())return 1;
    if(*owner.insert(owner.begin(),4)!=4 || owner.size()!=4)return 2;
    int expected=1;
    for(auto value:owner)if(value!=expected++)return 3;
    return 42;
}
