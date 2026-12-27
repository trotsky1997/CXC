// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_strict_unexpected_local_lowir.hpp"
#include "lowir/builder.h"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
using namespace lowir_model;
int main(){
    lowir::FunctionBody b;
    const auto ptr=Type::scalar(TypeKind::Ptr), byte=Type::scalar(TypeKind::U8),i64=Type::scalar(TypeKind::I64);
    lowir::Slot slot{};slot.type=Type::object(16,3);b.slots={slot,slot};
    b.literals={{0,0},{8,0},{1,0},{UINT64_MAX-58,UINT64_MAX}};
    auto lit=[](unsigned i){return Value::make(ValueKind::Integer,i);};
    auto append=[&](lowir::Instruction ins,Type result=Type::scalar(TypeKind::Void)){
        auto id=InstId(b.instructions.size());if(id)b.instructions.back().next=id;
        ins.next=kNoId;
        if(!result.is_void()){ins.result=TempId(b.temps.size());lowir::Temp t{};t.type=result;t.def=id;b.temps.push_back(t);}
        b.instructions.push_back(ins);return id;
    };
    auto val=[&](InstId id){return Value::temp(b.instructions[id].result);};
    auto address=[&](unsigned s,unsigned f,bool nested){
        auto a=lowir::make_instruction(Opcode::Addr,ptr);a.ops[0]=Value::slot(s);auto root=append(a,ptr);
        auto i=lowir::make_instruction(Opcode::Index,Type::scalar(TypeKind::I8));i.sub=ir_model::IPK_FIELD;
        i.set_index_bounds(IndexBounds::InBounds);i.ops[0]=val(root);i.ops[1]=lit(0);
        if(nested){auto p=append(i,ptr);i.ops[0]=val(p);}
        i.ops[1]=lit(f);return append(i,ptr);
    };
    auto store=[&](unsigned slot,unsigned field,Value value,bool nested){
        const auto p=address(slot,field,nested);
        auto i=lowir::make_instruction(Opcode::Store,field?i64:byte);i.flags=IF_TYPED;i.ops[0]=value;i.ops[1]=val(p);return append(i);
    };
    auto load=[&](unsigned slot,unsigned field,bool nested){
        const auto p=address(slot,field,nested);
        auto i=lowir::make_instruction(Opcode::Load,field?i64:byte);i.flags=IF_TYPED;i.ops[0]=val(p);return append(i,field?i64:byte);
    };
    const auto i0=store(0,0,lit(2),false),i1=store(0,1,lit(3),false);
    const auto l0=load(0,0,false),l1=load(0,1,false);
    const auto s0=store(1,0,val(l0),true),s1=store(1,1,val(l1),true);
    const auto r0=load(1,0,true);
    auto cmp=lowir::make_instruction(Opcode::Compare,byte);cmp.sub=uint8_t(ComparePredicate::Ne);
    cmp.ops[0]=val(r0);cmp.ops[1]=lit(2);const auto c0=append(cmp,byte);
    const auto r1=load(1,1,true);cmp.type=i64;cmp.ops[0]=val(r1);cmp.ops[1]=lit(3);const auto c1=append(cmp,byte);
    auto ret=lowir::make_instruction(Opcode::Return,Type::scalar(TypeKind::I32));ret.ops[0]=lit(2);append(ret);
    lowir::Block block{};block.first=0;block.last=b.instructions.size()-1;b.blocks={block};b.layout={0};
    UnexpectedLocalLowirInput in;in.source=0;in.destination=1;in.comparisons={c0,c1};
    in.initial_bits={1,UINT64_MAX-58};in.compare_bits=in.initial_bits;in.predicates={ComparePredicate::Ne,ComparePredicate::Ne};
    unsigned n=0;
    const auto run=[&](bool expected){auto p=check_unexpected_local_lowir(b,in);if(p.accepted()!=expected)std::cerr<<p.error<<'\n';
        assert(p.accepted()==expected);++n;};
    run(true);
    auto saved=b.instructions[s0].ops[0];b.instructions[s0].ops[0]=val(l1);run(false);b.instructions[s0].ops[0]=saved;
    saved=b.instructions[s1].ops[0];b.instructions[s1].ops[0]=lit(3);run(false);b.instructions[s1].ops[0]=saved;
    b.instructions[l0].flags=IF_TYPED|IF_VOLATILE;run(false);b.instructions[l0].flags=IF_TYPED;
    in.destination=0;run(false);in.destination=1;
    b.literals[3].high=0;run(false);b.literals[3].high=UINT64_MAX;
    const auto offset_id=b.temps[b.instructions[s1].ops[1].index].def;
    saved=b.instructions[offset_id].ops[1];b.instructions[offset_id].ops[1]=lit(0);run(false);b.instructions[offset_id].ops[1]=saved;
    saved=b.instructions[c0].ops[0];b.instructions[c0].ops[0]=val(l0);run(false);b.instructions[c0].ops[0]=saved;
    in.comparisons[1]=c0;run(false);in.comparisons[1]=c1;
    b.instructions[i0].op=Opcode::CopyObject;run(false);b.instructions[i0].op=Opcode::Store;
    b.instructions[i1].ops[0]=lit(2);run(false);b.instructions[i1].ops[0]=lit(3);
    // Real linked-list order mutation: the source read is now after
    // the destination store consuming it. Restore exact chain.
    const auto first_next=b.instructions[l0].next,store_next=b.instructions[s0].next;
    b.instructions[l0-1].next=first_next;b.instructions[s0].next=l0;b.instructions[l0].next=store_next;
    run(false);
    b.instructions[l0-1].next=l0;b.instructions[l0].next=first_next;b.instructions[s0].next=store_next;
    const auto end=b.instructions.size()-1;saved=b.instructions[end].ops[0];
    b.instructions[end].ops[0]=b.instructions[r0].ops[0];run(false);b.instructions[end].ops[0]=saved;
    run(true);std::cout<<"Native exact unexpected local LowIR witness "<<n<<" PASS\n";
}
