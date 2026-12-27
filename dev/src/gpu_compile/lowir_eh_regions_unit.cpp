#include "lowir_eh_regions.hpp"

#include <cassert>

namespace cxc { namespace gpu_compile {
namespace {

// Unit case: a marker sequence spanning two existing blocks is
// preserved with its original instruction, block, and source identifiers.
void lowir_eh_regions_preserve_markers_and_blocks()
{
    lowir::FunctionBody body;
    body.blocks.resize(2);
    body.layout = {0, 1};
    body.instructions.resize(4);

    body.blocks[0].first = 0;
    body.blocks[0].last = 1;
    body.instructions[0].op = lowir::Opcode::EhTry;
    body.instructions[0].location = 1;
    body.instructions[0].next = 1;
    body.instructions[1].op = lowir::Opcode::EhCleanup;
    body.instructions[1].location = 2;
    body.instructions[1].next = lowir::kNoId;

    body.blocks[1].first = 2;
    body.blocks[1].last = 3;
    body.instructions[2].op = lowir::Opcode::EhCatch;
    body.instructions[2].location = 3;
    body.instructions[2].next = 3;
    body.instructions[3].op = lowir::Opcode::EhEnd;
    body.instructions[3].location = 4;
    body.instructions[3].next = lowir::kNoId;

    body.locations.resize(4);
    body.locations[0] = lowir::DebugLocation{ 10, 20, 1 };
    body.locations[1] = lowir::DebugLocation{ 10, 21, 1 };
    body.locations[2] = lowir::DebugLocation{ 11, 5, 2 };
    body.locations[3] = lowir::DebugLocation{ 11, 6, 2 };

    const LowirEhRegions regions = collect_lowir_eh_regions(body);
    assert(regions.markers.size() == 4);
    assert(regions.markers[0].kind == LowirEhRegionMarkerKind::Try);
    assert(regions.markers[0].instruction == 0 && regions.markers[0].block == 0);
    assert(regions.markers[0].source_id == 1);
    assert(regions.markers[0].source.line == 20);
    assert(regions.markers[1].kind == LowirEhRegionMarkerKind::Cleanup);
    assert(regions.markers[1].instruction == 1 && regions.markers[1].block == 0);
    assert(regions.markers[2].kind == LowirEhRegionMarkerKind::Catch);
    assert(regions.markers[2].instruction == 2 && regions.markers[2].block == 1);
    assert(regions.markers[3].kind == LowirEhRegionMarkerKind::End);
    assert(regions.markers[3].instruction == 3 && regions.markers[3].block == 1);
    assert(regions.markers[3].source_id == 4);
}

namespace {
void lowir_eh_regions_bounds_and_order()
{
    using lowir::Opcode;
    lowir::FunctionBody body;
    assert(collect_lowir_eh_regions(body).markers.empty());
    body.blocks.resize(4);
    body.instructions.resize(67);
    body.locations.push_back({10,20,1,3});
    body.locations.push_back({11,6,2,4});
    for(lowir::InstId id=0;id<67;++id) {
        auto& inst=body.instructions[id];inst.op=Opcode::Return;
        inst.location=0;inst.next=id+1;
    }
    body.instructions[0].op=Opcode::EhTry;body.instructions[0].location=1;
    body.instructions[63].op=Opcode::EhEnd;body.instructions[63].next=66;
    body.instructions[64].op=Opcode::EhCatchAll;body.instructions[64].location=2;
    body.instructions[65].op=Opcode::EhFilter;body.instructions[65].next=64;
    body.instructions[66].op=Opcode::EhTry; // unplaced, beyond explicit last
    body.blocks[0].first=0;body.blocks[0].last=63;
    body.blocks[1].first=64;body.blocks[1].last=lowir::kNoId;
    body.blocks[2].first=63;body.blocks[2].last=63;
    body.blocks[3].first=100;body.blocks[3].last=lowir::kNoId;
    body.layout={1,0,2,0,3,99};
    for(int control=0;control<2;++control) {
        if(control==1)body.instructions[65].next=100;
        const auto rows=collect_lowir_eh_regions(body);
        assert(rows.markers.size()==4);
        const auto& a=rows.markers[0];
        const auto& b=rows.markers[1];
        const auto& c=rows.markers[2];
        const auto& d=rows.markers[3];
        assert(a.kind==LowirEhRegionMarkerKind::CatchAll&&a.instruction==64&&a.block==1&&a.source_id==2);
        assert(a.source.file==11&&a.source.line==6&&a.source.column==2&&a.source.scope==4);
        assert(b.kind==LowirEhRegionMarkerKind::Filter&&b.instruction==65&&b.block==1&&b.source_id==0);
        assert(b.source.file==0&&b.source.line==0&&b.source.column==0&&b.source.scope==0);
        assert(c.kind==LowirEhRegionMarkerKind::Try&&c.instruction==0&&c.block==0&&c.source_id==1);
        assert(c.source.file==10&&c.source.line==20&&c.source.column==1&&c.source.scope==3);
        assert(d.kind==LowirEhRegionMarkerKind::End&&d.instruction==63&&d.block==0&&d.source_id==0);
    }
}
}

} } }

int main()
{
    cxc::gpu_compile::lowir_eh_regions_preserve_markers_and_blocks();
    cxc::gpu_compile::lowir_eh_regions_bounds_and_order();
    return 0;
}
