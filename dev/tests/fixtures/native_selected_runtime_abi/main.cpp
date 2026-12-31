// SPDX-License-Identifier: Apache-2.0
#include <cstdint>
static thread_local constinit std::int32_t marker=17;
int main() {
    if(marker!=17)return 1;
    try {
        throw marker;
    } catch(int value) {
        if(value!=17)return 2;
        marker=value+25;
    }
    return marker;
}
