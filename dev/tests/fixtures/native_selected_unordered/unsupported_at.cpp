// SPDX-License-Identifier: Apache-2.0
#include <unordered_map>
#include <unordered_set>
int main(){
    std::unordered_map<int,int> values;
    const auto& read=values;
    read.at(1)=7;
}
