#include "lowir_block_schedule.hpp"
#include <cassert>
using namespace cxc::gpu_compile;
int main(){
    lowir::FunctionBody body;
    lowir::Instruction a{},b{},c{};
    a.op=b.op=lowir::Opcode::Const;c.op=lowir::Opcode::Store;
    a.next=1;b.next=2;c.next=lowir::kNoId;
    body.instructions={a,b,c};body.layout={0};body.blocks.push_back({0,0,2,lowir::BlockKind::Plain});
    auto result=lowir_block_schedule(body);assert(result);
    assert(result.blocks[0].batches.size()==2&&result.blocks[0].batches[0].instructions.size()==2);
    assert(result.blocks[0].batches[1].barrier);
}
