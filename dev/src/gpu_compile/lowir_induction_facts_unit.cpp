#include "lowir_induction_facts.hpp"
#include <cassert>
using namespace cxc::gpu_compile;
int main(){
    using namespace lowir;
    FunctionBody body;LowirCfg cfg;cfg.block_ids={0,1,2};
    body.blocks.resize(3);body.blocks[1].first=0;body.blocks[1].last=0;
    Instruction phi{};phi.op=Opcode::Phi;phi.result=0;phi.type=Type::scalar(TypeKind::I64);
    phi.extra_count=4;phi.next=kNoId;
    Instruction step{};step.op=Opcode::Binary;step.sub=static_cast<std::uint8_t>(BinaryOp::Add);
    step.ops[0]=Value::temp(0);step.ops[1]=Value::make(ValueKind::Integer,0);step.result=1;
    body.instructions={phi,step};body.literals={{3,0}};body.temps.resize(2);body.temps[1].def=1;
    body.operands={Value::block(0),Value::make(ValueKind::Integer,0),Value::block(2),Value::temp(1)};
    LowirLoopForest forest;LowirNaturalLoop loop;loop.header=1;loop.latches={2};loop.members={1,2};forest.loops.push_back(loop);
    auto result=lowir_induction_facts(body,cfg,forest);assert(result.size()==1&&result[0].stride==3);
}
