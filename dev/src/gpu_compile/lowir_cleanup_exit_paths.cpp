#include "lowir_cleanup_exit_paths.hpp"
namespace cxc::gpu_compile {
CleanupExitPaths collect_cleanup_exit_paths(const lowir::FunctionBody& body,const NativeExceptionFlowSummary& flow,
    std::size_t limit) {
    CleanupExitPaths result;
    auto append=[&](CleanupExitObservation row) {
        if(result.rows.size()>=limit){result.truncated=true;return false;}
        result.rows.push_back(row);return true;
    };
    for(const auto& path:flow.paths) {
        if(path.handler.kind!=LowirEhRegionMarkerKind::Cleanup)continue;
        bool observed=false;
        for(auto id:path.reachable_blocks) {
            if(id>=body.blocks.size())continue;
            const auto exit=body.blocks[id].last;
            if(exit>=body.instructions.size())continue;
            const auto& instruction=body.instructions[exit];
            CleanupExitKind kind=CleanupExitKind::unknown;
            switch(instruction.op) {
            case lowir::Opcode::Return:kind=CleanupExitKind::return_value;break;
            case lowir::Opcode::Throw:kind=CleanupExitKind::throw_exception;break;
            case lowir::Opcode::Resume:kind=CleanupExitKind::resume_exception;break;
            case lowir::Opcode::Unreachable:kind=CleanupExitKind::unreachable;break;
            default:continue;
            }
            if(!append({path.edge.origin,path.handler.instruction,exit,id,kind,body.location_of(instruction)}))return result;
            observed=true;
        }
        if(!observed&&!append({path.edge.origin,path.handler.instruction,lowir::kNoId,lowir::kNoId,
            CleanupExitKind::unknown,path.handler.source}))return result;
    }
    return result;
}
}
