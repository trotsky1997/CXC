// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_slot_init_partitions.hpp"
#include "lowir/builder.h"
#include <cassert>
using namespace cxc::gpu_compile;
using namespace lowir_model;
int main(){
    const auto i32=Type::scalar(TypeKind::I32), ptr=Type::scalar(TypeKind::Ptr);
    const auto byte=Type::scalar(TypeKind::I8);
    lowir::FunctionBody b;
    lowir::Slot slot{};slot.type=Type::object(8,2);b.slots.push_back(slot);
    b.literals={{0,0},{4,0},{42,0}};
    auto literal=[](uint32_t n){return Value::make(ValueKind::Integer,n);};
    auto append=[&](lowir::Instruction i,Type result=Type::scalar(TypeKind::Void)){
        const auto id=static_cast<InstId>(b.instructions.size());
        if (!b.instructions.empty()) b.instructions.back().next=id;
        i.next=kNoId;
        if (!result.is_void()){
            i.result=static_cast<TempId>(b.temps.size());
            lowir::Temp t{};t.type=result;t.def=id;b.temps.push_back(t);
        }
        b.instructions.push_back(i);return id;
    };
    auto addr=lowir::make_instruction(Opcode::Addr,ptr);addr.ops[0]=Value::slot(0);
    append(addr,ptr);
    auto field=lowir::make_instruction(Opcode::Index,byte);field.sub=ir_model::IPK_FIELD;
    field.set_index_bounds(IndexBounds::InBounds);field.ops[0]=Value::temp(0);field.ops[1]=literal(0);
    append(field,ptr);
    auto store=lowir::make_instruction(Opcode::Store,i32);store.flags=IF_TYPED;store.ops[0]=literal(2);store.ops[1]=Value::temp(1);
    append(store);
    field.ops[1]=literal(1);append(field,ptr);
    auto load=lowir::make_instruction(Opcode::Load,i32);load.flags=IF_TYPED;load.ops[0]=Value::temp(2);
    const auto read=append(load,i32);
    auto ret=lowir::make_instruction(Opcode::Return,i32);ret.ops[0]=Value::temp(3);append(ret);
    lowir::Block block{};block.first=0;block.last=b.instructions.size()-1;b.blocks.push_back(block);b.layout={0};
    std::vector<LowirObjectFieldRegion> regions={{0,0,i32,"first"},{0,4,i32,"second"}};
    const auto run=[&](){
        auto g=lower_closed_object_slot_init_partitions(b,regions);
        assert(g.supported() && g.object_regions==2 && g.object_field_reads==1 && g.object_field_writes==1);
        std::vector<StrictFactsResult> results;
        for(const auto& part:g.partitions){auto r=analyze_init_facts(part,Device::cpu,4096);assert(r);results.push_back(std::move(r.value));}
        return slot_init_partition_diagnostics(g,results);
    };
    auto bad=run();assert(bad.size()==1 && bad[0].slot==0 && bad[0].field_offset==4 && bad[0].instruction==read);
    b.instructions[3].ops[1]=literal(0);assert(run().empty());
    b.instructions[3].ops[1]=literal(2);
    assert(!lower_closed_object_slot_init_partitions(b,regions).supported());
    b.instructions[3].ops[1]=literal(1);
    b.instructions[read].type=Type::scalar(TypeKind::I16);
    assert(!lower_closed_object_slot_init_partitions(b,regions).supported());
    b.instructions[read].type=i32;
    b.instructions[read].flags=IF_TYPED|IF_VOLATILE;
    assert(!lower_closed_object_slot_init_partitions(b,regions).supported());
    b.instructions[read].flags=IF_TYPED;
    b.instructions.back().ops[0]=Value::temp(2);
    assert(!lower_closed_object_slot_init_partitions(b,regions).supported());
    b.instructions.back().ops[0]=Value::temp(3);
    regions[1].byte_offset=0;
    assert(!lower_closed_object_slot_init_partitions(b,regions).supported());
    assert(!lower_closed_object_slot_init_partitions(b,{}).supported());
}
