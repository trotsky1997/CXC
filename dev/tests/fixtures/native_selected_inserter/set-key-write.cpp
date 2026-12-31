// SPDX-License-Identifier: Apache-2.0
#include <set>
int main(){
    std::set<int> owner;
    *owner.insert(owner.begin(),42)=3;
    return 42;
}
