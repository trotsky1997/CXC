// SPDX-License-Identifier: Apache-2.0
#include <map>
int main(){
    std::map<int,int> owner;
    auto it=owner.insert(owner.end(),std::map<int,int>::value_type{1,42});
    it->first=3;
    return 42;
}
