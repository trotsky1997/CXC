// SPDX-License-Identifier: Apache-2.0
#include "support/data_item_offset_cache.h"
#include <stdexcept>

struct Layout {
    uint32_t calls = 0;
    uint32_t fail_at = static_cast<uint32_t>(-1);
    uint64_t step = 2;
    uint32_t initial_zero = 128;
    uint64_t operator()(uint32_t index, uint64_t cursor) {
        ++calls;
        if (index == fail_at) throw 71;
        return index < initial_zero ? cursor : cursor + step;
    }
};

int main()
{
    lowir::DataItemOffsetCache cache(4);
    uint64_t at = 999;
    Layout a;
    if (cache.seek(41,4096,100,at,a) != 0 || at || a.calls || cache.entry_count()) return 1;
    // Sparse positions 0,64,128 all have position zero. The last
    // equal position wins exactly as original upper_bound(want)-1.
    if (cache.seek(41,4097,0,at,a) != 128 || at || a.calls != 4097 || cache.entry_count()!=1) return 2;
    if (cache.seek(41,4097,127,at,a) != 128 || at || a.calls != 4097) return 3;
    if (cache.seek(41,4097,128,at,a) != 192 || at != 128 || a.calls != 4097) return 4;
    if (cache.seek(41,4097,7937,at,a) != 4096 || at != 7936 || a.calls != 4097) return 5;
    if (cache.seek(41,4097,static_cast<uint64_t>(-1),at,a) != 4096 || at != 7936) return 6;

    // first item and count are both parts of actual cache identity.
    Layout b; b.initial_zero=0; b.step=3;
    if (cache.seek(42,4097,191,at,b) != 0 || at || b.calls!=4097 || cache.entry_count()!=2) return 7;
    if (cache.seek(42,4097,192,at,b) != 64 || at!=192 || b.calls!=4097) return 8;
    Layout c; c.initial_zero=0; c.step=1;
    if (cache.seek(41,4098,64,at,c) != 64 || at!=64 || c.calls!=4098 || cache.entry_count()!=3) return 9;
    if (cache.seek(41,4097,128,at,a) != 192 || at!=128 || a.calls!=4097) return 10;

    // Exact staged failure, no partially published row; retry computes
    // all items and preserves the previously accepted three cache rows.
    Layout failed; failed.fail_at=130;
    try { cache.seek(43,4097,0,at,failed); return 11; }
    catch (int value) { if (value!=71) return 12; }
    if (failed.calls!=131 || cache.entry_count()!=3) return 13;
    Layout recovered; recovered.initial_zero=0; recovered.step=5;
    if (cache.seek(43,4097,320,at,recovered)!=64 || at!=320 || recovered.calls!=4097 || cache.entry_count()!=4) return 14;
    if (cache.seek(43,4097,321,at,recovered)!=64 || at!=320 || recovered.calls!=4097) return 15;

    // The actual bounded owner refuses a new row and preserves prior
    // rows. This is deterministic capacity refusal, not resource OOM.
    Layout refused;
    try { cache.seek(44,4097,0,at,refused); return 16; }
    catch (const std::length_error&) {}
    if (refused.calls!=4097 || cache.entry_count()!=4) return 17;
    if (cache.seek(41,4098,65,at,c)!=64 || at!=64 || c.calls!=4098) return 18;
    if (cache.seek(42,4097,192,at,b)!=64 || at!=192 || b.calls!=4097) return 19;

    const auto& work=cache.association_work();
    if(work.insertions!=4 || work.node_allocations!=4 || work.probes==0) return 20;
    if(a.calls+b.calls+c.calls+failed.calls+recovered.calls+refused.calls != 20617) return 21;
    return 42;
}
