// SPDX-License-Identifier: Apache-2.0
#include <iterator>
#include <map>
int main(){
    std::map<int,int> owner;
    auto out=std::inserter(owner,owner.begin());
    std::map<int,int>::value_type value{1,2};
    *out=value;
    *out=std::map<int,int>::value_type{3,4};
    *out=std::map<int,int>::value_type{2,8};
    *out=std::map<int,int>::value_type{1,9};
    if(owner.size()!=3 || owner.at(1)!=2 || owner.at(2)!=8 || owner.at(3)!=4)return 1;
    auto i=owner.insert(owner.end(),value);
    if(i!=owner.begin() || i->second!=2)return 2;
    i=owner.insert(owner.begin(),std::map<int,int>::value_type{4,16});
    if(i->first!=4 || i->second!=16 || owner.size()!=4)return 3;
    return 42;
}
