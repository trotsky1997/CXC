// SPDX-License-Identifier: Apache-2.0
#include "shared.hpp"

int observe_ints(std::initializer_list<int> list) {
    int items=0,code=0;
    for (const int value : list) {
        ++items;
        code=code*10+value;
    }
    if(static_cast<std::size_t>(items)!=list.size()) return -1;
    if(list.empty()!=(items==0)) return -2;
    if(std::begin(list)!=list.data() || std::end(list)!=list.end()) return -3;
    return code;
}
int observe_items(std::initializer_list<Tracked> list) {
    int items=0,code=0;
    for (const Tracked& item : list) {
        ++items;
        code=code*10+item.id;
    }
    return static_cast<std::size_t>(items)==list.size()?code:-1;
}
