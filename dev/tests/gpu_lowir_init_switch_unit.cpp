// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_init_facts.hpp"
#include "gpu_compile/lowir_slot_init_partitions.hpp"
#include "lowir/builder.h"
#include <cstdlib>

using namespace cxc::gpu_compile;
using namespace lowir_model;
namespace {
void require(bool condition) { if(!condition) std::abort(); }
lowir::FunctionBody graph()
{
    lowir::FunctionBody body;
    auto i32=Type::scalar(TypeKind::I32), v=Type::scalar(TypeKind::Void);
    lowir::Slot slot{};
    slot.type=i32;
    body.slots.push_back(slot);
    body.literals.push_back({0,0});
    body.literals.push_back({1,0});
    lowir::Temp parameter{};parameter.type=i32;parameter.def=lowir::kNoId;
    body.temps.push_back(parameter);body.parameter_count=1;
    body.operands={Value::make(ValueKind::Integer,0),Value::block(1),Value::make(ValueKind::Integer,1),Value::block(2)};
    auto sw=lowir::make_instruction(Opcode::Switch,i32);
    sw.ops[0]=Value::temp(0);sw.ops[1]=Value::block(3);sw.extra_first=0;sw.extra_count=4;
    sw.next=lowir::kNoId;
    auto jump=lowir::make_instruction(Opcode::Jump,v);
    jump.ops[0]=Value::block(3);jump.next=lowir::kNoId;
    auto ret=lowir::make_instruction(Opcode::Return,v);ret.next=lowir::kNoId;
    body.instructions={sw,jump,jump,ret};
    for(unsigned k=0;k<4;++k) {
        lowir::Block b{};b.first=k;b.last=k;
        body.blocks.push_back(b);body.layout.push_back(k);
    }
    return body;
}
void reject(const lowir::FunctionBody& body)
{
    require(!lower_init_facts(body).supported());
    const auto p=lower_slot_init_partitions(body);
    require(!p.supported()&&p.partitions.empty());
}
}
int main()
{
    const auto valid=graph();
    const auto legacy=lower_init_facts(valid);
    const auto partitioned=lower_slot_init_partitions(valid);
    require(legacy.supported()&&partitioned.supported()&&partitioned.partitions.size()==1);
    for(const auto* g:{&legacy,&partitioned.partitions[0]}) {
        require(g->nodes.size()==5);
        require(g->nodes[2].predecessors.size()==1&&g->nodes[2].predecessors[0]==1);
        require(g->nodes[3].predecessors.size()==1&&g->nodes[3].predecessors[0]==1);
        require(g->nodes[4].predecessors.size()==3);
    }
    auto bad=valid;bad.instructions[0].extra_count=3;reject(bad);
    bad=valid;bad.instructions[0].extra_first=UINT32_MAX;reject(bad);
    bad=valid;bad.operands[0]=Value::slot(0);reject(bad);
    bad=valid;bad.operands[0]=Value::make(ValueKind::Integer,2);reject(bad);
    bad=valid;bad.operands[1]=Value::make(ValueKind::Integer,0);reject(bad);
    bad=valid;bad.operands[3]=Value::block(9);reject(bad);
    bad=valid;bad.instructions[0].ops[1]=Value::block(9);reject(bad);
}
