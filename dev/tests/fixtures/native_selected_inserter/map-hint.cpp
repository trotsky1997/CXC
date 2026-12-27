// SPDX-License-Identifier: Apache-2.0
#include <iterator>
#include <map>
int main(){
    std::map<int,int> owner;
    auto out=std::inserter(owner,owner.begin());
    std::map<int,int>::value_type value{1,2};
    *out=value;
    return 42;
}
