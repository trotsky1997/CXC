// SPDX-License-Identifier: Apache-2.0
#include <map>
int main(){
    std::map<int,int> values;
    const auto& read=values;
    read.at(1)=7;
}
