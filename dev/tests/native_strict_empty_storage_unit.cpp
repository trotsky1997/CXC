// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_slot_init_partitions.hpp"
#include "lowir/builder.h"
#include <cassert>

using namespace cxc::gpu_compile;
using namespace lowir_model;

namespace {
lowir::FunctionBody local(bool clear) {
    lowir::FunctionBody b;
    lowir::Slot s{};
    s.kind=SlotKind::Plain;
    s.type=Type::object(1,0);
    b.slots.push_back(s);
    lowir::Temp t{};
    t.type=b.pointer_type();t.def=0;
    b.temps.push_back(t);
    auto addr=lowir::make_instruction(Opcode::Addr,t.type);
    addr.result=0;addr.ops[0]=Value::slot(0);addr.next=1;
    b.instructions.push_back(addr);
    if(clear) {
        auto zero=lowir::make_instruction(Opcode::ZeroInit,Type::scalar(TypeKind::Void));
        zero.immediate=1;zero.ops[0]=Value::temp(0);zero.next=2;
        b.instructions.push_back(zero);
    }
    b.literals.push_back({42,0});
    auto ret=lowir::make_instruction(Opcode::Return,Type::scalar(TypeKind::I32));
    ret.ops[0]=Value::make(ValueKind::Integer,0);
    b.instructions.push_back(ret);
    lowir::Block block{};
    block.first=0;block.last=static_cast<InstId>(b.instructions.size()-1);
    b.blocks.push_back(block);b.layout.push_back(0);
    return b;
}

void reject(const lowir::FunctionBody& b,LowirEmptyStorage check) {
    auto graph=lower_closed_empty_slot_init_partitions(b,check);
    assert(!graph.supported()&&graph.partitions.empty());
}
}

int main() {
    for(bool clear:{false,true}) {
        const auto base=local(clear);
        const LowirEmptyStorage check{0,clear};
        const auto graph=lower_closed_empty_slot_init_partitions(base,check);
        assert(graph.supported()&&graph.partitions.size()==1);
        assert(!graph.object_regions&&!graph.object_field_reads&&!graph.object_field_writes);
        const auto& part=graph.partitions.front();
        assert(part.nodes.size()==base.instructions.size()+1&&part.fact_to_slot.empty()&&
               part.fact_to_field_offset.empty());
        auto result=analyze_init_facts(part,Device::cpu,4096);
        assert(result&&slot_init_partition_diagnostics(graph,{result.value}).empty());
        // No other call site gains the fieldless exception.
        assert(!lower_closed_object_slot_init_partitions(base,{}).supported());
        assert(!lower_closed_lexical_slot_init_partitions(base,{},{}).supported());
        reject(base,{1,clear});
        reject(base,{0,!clear});
        const auto change=[&](auto mutate) {
            auto b=base;
            mutate(b);
            reject(b,check);
        };
        change([](auto& b){b.slots[0].type=Type::object(2,0);});
        change([](auto& b){b.slots[0].type=Type::object(1,1);});
        change([](auto& b){b.slots[0].type=Type::scalar(TypeKind::U8);});
        change([](auto& b){b.slots[0].kind=SlotKind::Tmpobj;});
        change([](auto& b){b.slots.push_back(b.slots[0]);});
        change([](auto& b){b.temps[0].def=kNoId;});
        change([](auto& b){b.instructions[0].flags=1;});
        change([](auto& b){b.instructions[0].ops[0]=Value::slot(1);});
        change([](auto& b){b.instructions.back().ops[0]=Value::temp(0);});
        change([](auto& b){b.instructions.back().ops[0]=Value::slot(0);});
        change([](auto& b){b.instructions.back().result=0;});
        change([](auto& b){b.operands.push_back(Value::temp(0));});
        change([](auto& b){b.instructions.push_back(b.instructions.front());});
        change([](auto& b){
            auto& i=b.instructions.back();
            i=lowir::make_instruction(Opcode::Call,Type::scalar(TypeKind::Void));
            i.ops[0]=Value::symbol(1);i.extra_count=1;b.operands.push_back(Value::slot(0));
        });
        change([](auto& b){
            b.temps.push_back(b.temps[0]);
            b.temps[1].def=b.blocks[0].last;
            auto addr=b.instructions[0];addr.result=1;addr.next=kNoId;
            b.instructions.back()=addr;
        });
        if(clear) {
            change([](auto& b){b.instructions[1].immediate=2;});
            change([](auto& b){b.instructions[1].sub=1;});
            change([](auto& b){b.instructions[1].flags=1;});
            change([](auto& b){b.instructions[1].ops[0]=Value::slot(0);});
            change([](auto& b){b.instructions[1].ops[1]=Value::temp(0);});
            change([](auto& b){b.instructions[1].op=Opcode::CopyObject;});
            change([](auto& b){b.instructions[1].op=Opcode::Load;});
            change([](auto& b){b.instructions[1].op=Opcode::Store;});
            change([](auto& b){
                auto second=b.blocks[0];second.first=1;
                b.blocks[0].last=0;b.blocks.push_back(second);b.layout.push_back(1);
            });
            change([](auto& b){b.instructions.back()=b.instructions[1];});
        }
    }
    // Unrelated scalar facts retain the real solver's diagnostic.
    auto b=local(false);
    const auto i32=Type::scalar(TypeKind::I32);
    lowir::Slot scalar{};scalar.type=i32;
    b.slots.push_back(scalar);
    lowir::Temp t{};t.def=1;t.type=i32;
    b.temps.push_back(t);
    auto load=lowir::make_instruction(Opcode::Load,i32);
    load.ops[0]=Value::slot(1);load.result=1;load.next=2;
    b.instructions[1]=load;
    auto ret=lowir::make_instruction(Opcode::Return,i32);
    ret.ops[0]=Value::temp(1);
    b.instructions.push_back(ret);b.blocks[0].last=2;
    auto graph=lower_closed_empty_slot_init_partitions(b,{0,false});
    assert(graph.supported()&&graph.partitions.size()==1);
    auto result=analyze_init_facts(graph.partitions.front(),Device::cpu,4096);
    assert(result);
    auto findings=slot_init_partition_diagnostics(graph,{result.value});
    assert(findings.size()==1&&findings[0].slot==1&&findings[0].instruction==1);
}
