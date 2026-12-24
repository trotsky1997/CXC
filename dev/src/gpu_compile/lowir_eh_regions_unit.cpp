#include "lowir_eh_regions.hpp"

#include <cassert>

namespace cxc { namespace gpu_compile {
namespace {

// Source-only unit case: a marker sequence spanning two existing blocks is
// preserved with its original instruction, block, and source identifiers.
void lowir_eh_regions_preserve_markers_and_blocks()
{
    lowir::FunctionBody body;
    body.blocks.resize(2);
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

} }
