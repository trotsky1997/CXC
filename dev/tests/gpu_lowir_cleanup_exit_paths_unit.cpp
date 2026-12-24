#include "gpu_compile/lowir_cleanup_exit_paths.hpp"
#include <cassert>
int main(){
    using namespace cxc::gpu_compile;
    lowir::FunctionBody body;
    body.blocks.resize(3);
    body.blocks[0].last=0;body.blocks[1].last=1;body.blocks[2].last=2;
    for(auto opcode:{lowir::Opcode::Resume,lowir::Opcode::Return,lowir::Opcode::Jump}){
        lowir::Instruction i{};i.op=opcode;body.instructions.push_back(i);
    }
    NativeExceptionFlowSummary flow;NativeExceptionPath path;
    path.handler.kind=LowirEhRegionMarkerKind::Cleanup;path.handler.instruction=5;path.edge.origin=3;
    path.reachable_blocks={0,1,2};flow.paths.push_back(path);
    auto result=collect_cleanup_exit_paths(body,flow);
    assert(result.rows.size()==2);
    assert(result.rows[0].kind==CleanupExitKind::resume_exception);
    assert(result.rows[1].kind==CleanupExitKind::return_value);
    assert(collect_cleanup_exit_paths(body,flow,1).truncated);
}
