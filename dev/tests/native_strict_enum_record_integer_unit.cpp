// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_strict_integer_rules.hpp"
#include "lowir/builder.h"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
using namespace lowir_model;
int main() {
    const auto byte=Type::scalar(TypeKind::U8), ptr=Type::scalar(TypeKind::Ptr);
    const auto i64=Type::scalar(TypeKind::I64);
    lowir::FunctionBody body;
    lowir::Slot slot{};slot.type=Type::object(16,3);body.slots.push_back(slot);body.slots.push_back(slot);
    body.literals={{0,0},{1,0},{256,0}};
    const auto literal=[](uint32_t n){return Value::make(ValueKind::Integer,n);};
    const auto append=[&](lowir::Instruction in,Type result=Type::scalar(TypeKind::Void)) {
        const auto id=static_cast<InstId>(body.instructions.size());
        if(id)body.instructions.back().next=id;
        in.next=kNoId;
        if(!result.is_void()) {
            in.result=static_cast<TempId>(body.temps.size());
            lowir::Temp t{};t.type=result;t.def=id;body.temps.push_back(t);
        }
        body.instructions.push_back(in);return id;
    };
    auto addr=lowir::make_instruction(Opcode::Addr,ptr);addr.ops[0]=Value::slot(0);
    append(addr,ptr);
    auto field=lowir::make_instruction(Opcode::Index,Type::scalar(TypeKind::I8));
    field.sub=ir_model::IPK_FIELD;field.set_index_bounds(IndexBounds::InBounds);
    field.ops[0]=Value::temp(0);field.ops[1]=literal(0);append(field,ptr);
    auto store=lowir::make_instruction(Opcode::Store,byte);store.flags=IF_TYPED;
    store.ops[0]=literal(1);store.ops[1]=Value::temp(1);append(store);
    // Fresh projection exactly as actual emitted local record comparison,
    // rather than reusing an arbitrary earlier address.
    const auto ad=append(addr,ptr);field.ops[0]=Value::temp(2);
    const auto ix=append(field,ptr);
    auto load=lowir::make_instruction(Opcode::Load,byte);load.flags=IF_TYPED;
    load.ops[0]=Value::temp(3);const auto ld=append(load,byte);
    auto cmp=lowir::make_instruction(Opcode::Compare,byte);cmp.sub=uint8_t(ComparePredicate::Eq);
    cmp.ops[0]=Value::temp(4);cmp.ops[1]=literal(1);const auto cp=append(cmp,i64);
    auto ret=lowir::make_instruction(Opcode::Return,i64);ret.ops[0]=Value::temp(5);append(ret);
    lowir::Block block{};block.first=0;block.last=body.instructions.size()-1;
    body.blocks.push_back(block);body.layout={0};
    const std::unordered_set<InstId> selected={cp};
    std::unordered_map<InstId,SlotId> witness={{cp,0}};
    unsigned n=0;
    const auto run=[&](bool expected,bool transfer=true,bool select=true) {
        auto proof=check_native_integer_rules(body,1u<<20,select?&selected:nullptr,transfer?&witness:nullptr);
        if(proof.accepted()!=expected) {
            std::cerr<<"enum record case "<<n+1<<" expected "<<expected<<" actual "<<proof.accepted()<<'\n';
            for(const auto& f:proof.findings)std::cerr<<f.code<<": "<<f.message<<'\n';
        }
        assert(proof.accepted()==expected);
        if(expected)assert(proof.checks==1&&proof.proved==1&&proof.enum_comparisons==1);
        else assert(proof.enum_comparisons==0&&!proof.findings.empty());
        ++n;
    };
    run(true);
    body.instructions[cp].sub=uint8_t(ComparePredicate::Ne);run(true);
    body.instructions[cp].sub=uint8_t(ComparePredicate::Eq);
    run(false,false); // no typed transfer; parameter-only path remains closed
    run(false,true,false);
    witness[cp]=1;run(false);witness[cp]=0; // wrong live slot identity
    body.instructions[ix].ops[1]=literal(1);run(false);body.instructions[ix].ops[1]=literal(0);
    body.instructions[ld].flags=IF_TYPED|IF_VOLATILE;run(false);body.instructions[ld].flags=IF_TYPED;
    body.instructions[cp].ops[1]=literal(2);run(false);body.instructions[cp].ops[1]=literal(1);
    body.instructions[cp].sub=uint8_t(ComparePredicate::Ult);run(false);
    body.instructions[cp].sub=uint8_t(ComparePredicate::Eq);
    body.instructions[ad].ops[0]=Value::slot(1);run(false);body.instructions[ad].ops[0]=Value::slot(0);
    run(true);
    std::cout<<"Native exact local enum comparison proof "<<n<<" PASS\n";
}
