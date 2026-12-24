#include "lowir_eh_regions.hpp"

namespace cxc { namespace gpu_compile {
namespace {
bool marker_kind(lowir::Opcode opcode, LowirEhRegionMarkerKind& kind)
{
    switch (opcode)
    {
    case lowir::Opcode::EhTry:
        kind = LowirEhRegionMarkerKind::Try;
        return true;
    case lowir::Opcode::EhCleanup:
        kind = LowirEhRegionMarkerKind::Cleanup;
        return true;
    case lowir::Opcode::EhCatch:
        kind = LowirEhRegionMarkerKind::Catch;
        return true;
    case lowir::Opcode::EhFilter:kind=LowirEhRegionMarkerKind::Filter;return true;
    case lowir::Opcode::EhCatchAll:kind=LowirEhRegionMarkerKind::CatchAll;return true;
    case lowir::Opcode::EhEnd:
        kind = LowirEhRegionMarkerKind::End;
        return true;
    default:
        return false;
    }
}
}

LowirEhRegions collect_lowir_eh_regions(const lowir::FunctionBody& body)
{
    LowirEhRegions result;
    std::vector<bool> seen(body.instructions.size());
    for (lowir::BlockId block_id : body.layout)
    {
        if(block_id>=body.blocks.size())continue;
        lowir::InstId instruction_id = body.blocks[block_id].first;
        while (instruction_id != lowir::kNoId && instruction_id < body.instructions.size() && !seen[instruction_id])
        {
            seen[instruction_id]=true;
            const lowir::Instruction& instruction = body.instructions[instruction_id];
            LowirEhRegionMarkerKind kind;
            if (marker_kind(instruction.op, kind))
            {
                LowirEhRegionMarker marker;
                marker.kind = kind;
                marker.instruction = instruction_id;
                marker.block = block_id;
                marker.source_id = instruction.location;
                marker.source = body.location_of(instruction);
                result.markers.push_back(marker);
            }
            if(instruction_id==body.blocks[block_id].last)break;
            instruction_id = instruction.next;
        }
    }
    return result;
}

} }
