// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_init_facts.hpp"
#include "gpu_compile/lowir_slot_init_partitions.hpp"
#include "lowir/builder.h"
#include <cstdlib>

using namespace cxc::gpu_compile;
using namespace lowir_model;
namespace {
void require(bool ok) { if(!ok)std::abort(); }
lowir::FunctionBody valid_body()
{
    lowir::FunctionBody body;
    const auto i32=Type::scalar(TypeKind::I32), v=Type::scalar(TypeKind::Void);
    lowir::Slot slot{};slot.type=i32;body.slots.push_back(slot);
    lowir::Temp param{};param.type=i32;param.def=lowir::kNoId;
    body.temps.push_back(param);body.parameter_count=1;
    body.literals.push_back({1,0});
    body.operands={Value::temp(0),Value::make(ValueKind::Integer,0)};
    auto call=lowir::make_instruction(Opcode::Call,i32);
    call.ops[0]=Value::symbol(0);call.extra_first=0;call.extra_count=2;call.next=1;
    auto ret=lowir::make_instruction(Opcode::Return,v);ret.next=lowir::kNoId;
    body.instructions={call,ret};
    lowir::Block b{};b.first=0;b.last=1;
    body.blocks.push_back(b);body.layout.push_back(0);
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
    const auto valid=valid_body();
    const auto legacy=lower_init_facts(valid);
    const auto parted=lower_slot_init_partitions(valid);
    require(legacy.supported()&&parted.supported()&&parted.partitions.size()==1);
    for(const auto* g:{&legacy,&parted.partitions[0]}) {
        require(g->nodes.size()==3);
        require(g->nodes[1].generate==0&&g->nodes[1].kill==0&&g->nodes[1].use_mask==0);
        require(g->nodes[2].predecessors.size()==1&&g->nodes[2].predecessors[0]==1);
    }
    auto bad=valid;bad.instructions[0].extra_first=UINT32_MAX;reject(bad);
    bad=valid;bad.instructions[0].ops[0]=Value::temp(0);reject(bad);
    bad=valid;bad.instructions[0].flags=IF_SIGNATURE;reject(bad);
    bad=valid;bad.instructions[0].ops[1]=Value::slot(0);reject(bad);
    bad=valid;bad.operands[0]=Value::slot(0);reject(bad);
    bad=valid;bad.operands[0]=Value::symbol(0);reject(bad);
    bad=valid;bad.operands[0]=Value::temp(1);reject(bad);
    bad=valid;bad.temps[0].type=Type::scalar(TypeKind::Ptr);reject(bad);
    bad=valid;bad.instructions[0].type=Type::scalar(TypeKind::Ptr);reject(bad);
    bad=valid;bad.operands[1]=Value::make(ValueKind::Integer,1);reject(bad);
}
