// SPDX-License-Identifier: Apache-2.0
#include <iterator>
#include <set>
int main(){
    std::set<int> owner;
    auto out=std::inserter(owner,owner.begin());
    *out=42;
    return 42;
}
