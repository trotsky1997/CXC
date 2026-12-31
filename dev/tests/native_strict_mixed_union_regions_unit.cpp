// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/lowir_slot_init_partitions.hpp"
#include "gpu_compile/native_strict_integer_rules.hpp"
#include "lowir/builder.h"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
using namespace lowir_model;
int main(){
    const auto u8=Type::scalar(TypeKind::U8),i64=Type::scalar(TypeKind::I64),ptr=Type::scalar(TypeKind::Ptr);
    lowir::FunctionBody b;lowir::Slot slot{};slot.type=Type::object(16,3);b.slots={slot,slot};
    b.literals={{0,0},{1,0},{8,0},{0x800000000000002aull,0},{0xffffffffffffffc5ull,0}};
    const auto literal=[](uint32_t n){return Value::make(ValueKind::Integer,n);};
    const auto append=[&](lowir::Instruction in,Type result=Type::scalar(TypeKind::Void)){
        const auto id=static_cast<InstId>(b.instructions.size());
        if(id)b.instructions.back().next=id;
        in.next=kNoId;
        if(!result.is_void()){in.result=static_cast<TempId>(b.temps.size());lowir::Temp t{};t.type=result;t.def=id;b.temps.push_back(t);}
        b.instructions.push_back(in);return id;
    };
    const auto result=[&](InstId id){return Value::temp(b.instructions[id].result);};
    const auto addr=[&](SlotId s){auto i=lowir::make_instruction(Opcode::Addr,ptr);i.ops[0]=Value::slot(s);return append(i,ptr);};
    const auto field=[&](InstId base,uint32_t off){auto i=lowir::make_instruction(Opcode::Index,Type::scalar(TypeKind::I8));i.sub=ir_model::IPK_FIELD;
        i.set_index_bounds(IndexBounds::InBounds);i.ops[0]=result(base);i.ops[1]=literal(off);return append(i,ptr);};
    const auto store=[&](InstId p,Type type,uint32_t n){auto i=lowir::make_instruction(Opcode::Store,type);i.flags=IF_TYPED;
        i.ops[0]=literal(n);i.ops[1]=result(p);return append(i);};
    const auto load=[&](InstId p,Type type){auto i=lowir::make_instruction(Opcode::Load,type);i.flags=IF_TYPED;i.ops[0]=result(p);return append(i,type);};
    const auto va=field(addr(0),0);store(va,i64,3);
    const auto ep0=field(addr(1),0),ec0=field(ep0,0);store(ec0,u8,1);
    const auto ep1=field(addr(1),0),ec1=field(ep1,2);store(ec1,i64,4);
    const auto vread=field(addr(0),0);load(vread,i64);
    const auto rparent=field(addr(1),0),rchild=field(rparent,0),rload=load(rchild,u8);
    auto cmp=lowir::make_instruction(Opcode::Compare,u8);cmp.sub=uint8_t(ComparePredicate::Ne);
    cmp.ops[0]=result(rload);cmp.ops[1]=literal(1);const auto cp=append(cmp,i64);
    const auto ip=field(addr(1),0),ic=field(ip,2);load(ic,i64);
    auto ret=lowir::make_instruction(Opcode::Return,i64);ret.ops[0]=result(cp);append(ret);
    lowir::Block block{};block.first=0;block.last=b.instructions.size()-1;b.blocks={block};b.layout={0};
    std::vector<LowirObjectFieldRegion> regions={{0,0,i64,"value"},{1,0,u8,"kind",false,true},{1,8,i64,"index",false,true}};
    const auto init=[&](){
        auto g=lower_closed_object_slot_init_partitions(b,regions);
        assert(g.supported()&&g.object_regions==3&&g.object_field_reads==3&&g.object_field_writes==3&&g.mixed_nested_projections==4);
        std::vector<StrictFactsResult> results;
        for(const auto& part:g.partitions){auto r=analyze_init_facts(part,Device::cpu,4096);assert(r);results.push_back(std::move(r.value));}
        assert(slot_init_partition_diagnostics(g,results).empty());
    };
    const std::unordered_set<InstId> selected={cp},nested={cp};
    std::unordered_map<InstId,SlotId> witness={{cp,1}};
    const auto integer=[&](bool yes,bool nested_transfer=true){
        const auto p=check_native_integer_rules(b,1u<<20,&selected,&witness,nested_transfer?&nested:nullptr);
        assert(p.accepted()==yes);
        if(yes)assert(p.checks==1&&p.proved==1&&p.enum_comparisons==1);
        else assert(!p.findings.empty()&&p.enum_comparisons==0);
    };
    const auto rejected=[&](){assert(!lower_closed_object_slot_init_partitions(b,regions).supported());};
    init();integer(true);integer(false,false); // old single-depth proof is not a nested witness
    b.instructions[rparent].ops[1]=literal(2);rejected();integer(false);b.instructions[rparent].ops[1]=literal(0);
    b.instructions[rchild].ops[1]=literal(2);rejected();integer(false);b.instructions[rchild].ops[1]=literal(0);
    b.instructions[rload].ops[0]=result(rparent);rejected();integer(false);b.instructions[rload].ops[0]=result(rchild);
    b.instructions[ic].ops[0]=result(rparent);rejected();b.instructions[ic].ops[0]=result(ip); // reused/unused parent
    witness[cp]=0;integer(false);witness[cp]=1;
    regions[2].mixed_nested=false;rejected();regions[2].mixed_nested=true;
    regions[2].byte_offset=4;rejected();regions[2].byte_offset=8;
    init();integer(true);
    std::cout<<"Native exact mixed storage nested region controls PASS"<<std::endl;
}
