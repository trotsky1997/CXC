// SPDX-License-Identifier: Apache-2.0
#include "../../../src/support/cfg_switch_range.h"
using opt::detail::cfg_switch_min;
using opt::detail::cfg_switch_max;
int main() {
    const std::uint64_t values[] = {
        0, 1, 0xffffffffULL, 0x100000000ULL,
        0x7fffffffffffffffULL, 0x8000000000000000ULL,
        0xfffffffffffffffeULL, 0xffffffffffffffffULL
    };
    unsigned tested = 0;
    for (unsigned i = 0; i < 8; ++i)
        for (unsigned j = 0; j < 8; ++j) {
            const auto a = values[i], b = values[j];
            const auto lo = cfg_switch_min(a,b), hi = cfg_switch_max(a,b);
            if (lo > a || lo > b || hi < a || hi < b ||
                (lo != a && lo != b) || (hi != a && hi != b)) return 1;
            if (a == b && (lo != a || hi != a)) return 2;
            ++tested;
        }
    if (tested != 64) return 3;
    // Actual CFG begins with UINT64_MAX, 0; an empty phi stays invalid.
    std::uint64_t low = 0xffffffffffffffffULL, high = 0;
    if (!(low > high)) return 4;
    const unsigned order[] = {6,4,3,2,7,0,5,1};
    for(unsigned i=0;i<8;++i) {
        const auto bits = values[order[i]];
        low=cfg_switch_min(low,bits); high=cfg_switch_max(high,bits);
        if(low>high || low>bits || high<bits) return 5;
    }
    if(low!=0 || high!=0xffffffffffffffffULL) return 6;
    return 42;
}
