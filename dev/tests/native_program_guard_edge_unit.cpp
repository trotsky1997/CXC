// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_program_guard_edge.hpp"
#include "lowir/builder.h"
#include <cassert>
#include <iostream>
using namespace lowir;
using namespace cxc::gpu_compile;
namespace {
struct Fixture {
    FunctionBody body;NativeProgramReadSite site;
    InstId provider,tag,compare=kNoId,branch,rd,failed;
    Fixture(bool value) {
        const auto u8=Type::scalar(TypeKind::U8),i64=Type::scalar(TypeKind::I64),v=Type::scalar(TypeKind::Void);
        site.callee=1;site.boolean_getter=2;site.guard_bit=value?1:0;
        body.literals={{0,0},{1,0}};
        auto begin=[&]() {Block block{};block.first=block.last=kNoId;body.blocks.push_back(block);body.layout.push_back(body.blocks.size()-1);};
        auto emit=[&](Instruction ins,Type result=Type::scalar(TypeKind::Void)){
            const auto at=InstId(body.instructions.size());auto& block=body.blocks.back();
            if(block.first==kNoId)block.first=at;else body.instructions[block.last].next=at;
            block.last=at;
            if(!result.is_void()) {ins.result=TempId(body.temps.size());body.temps.push_back({0,result,at,TempKind::Plain});}
            body.instructions.push_back(ins);return at;
        };
        begin();auto call=make_instruction(Opcode::Call,v);call.ops[0]=Value::symbol(site.callee);provider=emit(call);
        call=make_instruction(Opcode::Call,u8);call.ops[0]=Value::symbol(site.boolean_getter);tag=emit(call,u8);
        auto cond=Value::temp(body.instructions[tag].result);
        if(value) {
            auto cmp=make_instruction(Opcode::Compare,u8);cmp.sub=uint8_t(ComparePredicate::Eq);
            cmp.ops[0]=cond;cmp.ops[1]=Value::make(ValueKind::Integer,0);
            compare=emit(cmp,i64);cond=Value::temp(body.instructions[compare].result);
        }
        auto br=make_instruction(Opcode::Branch,v);br.ops[0]=cond;br.ops[1]=Value::block(1);br.ops[2]=Value::block(2);branch=emit(br);
        begin();failed=emit(make_instruction(Opcode::Return,v));
        begin();Slot slot{};slot.kind=SlotKind::Plain;slot.type=u8;body.slots={slot};
        auto load=make_instruction(Opcode::Load,u8);load.ops[0]=Value::slot(0);rd=emit(load,u8);
        site.field.instruction=rd;emit(make_instruction(Opcode::Return,v));
    }
    NativeProgramGuardEdge run(bool stale=false) {
        auto cfg=lower_cfg(body);if(!cfg)return {};
        auto dom=dominators(cfg.value.predecessor_offsets,cfg.value.predecessors,{cfg.value.entry},Device::cpu);assert(dom);
        auto in=lower_use_def(body);assert(in);auto uses=use_def_cpu(in.value.input,in.value.value_count);assert(uses);
        if(stale)dom.value.dominators[2].push_back(2);
        return observe_native_program_guard_edge(body,site,provider,tag,cfg.value,dom.value,in.value,uses.value);
    }
};
}
int main() {
    for(bool value:{false,true}) {
        Fixture f(value);auto r=f.run();assert(r.observed()&&r.from==0&&r.continuation==2&&r.read_block==2&&
            r.branch==f.branch&&r.compare==f.compare&&r.blocks==3&&r.edges==2);
    }
    unsigned negatives=0;
    const auto reject=[&](Fixture& f){auto r=f.run();assert(!r.observed()&&r.branch==kNoId);++negatives;};
    {Fixture f(true);f.site.guard_bit=0;reject(f);}
    {Fixture f(false);f.site.guard_bit=1;reject(f);}
    {Fixture f(true);f.body.instructions[f.compare].sub=uint8_t(ComparePredicate::Ne);reject(f);}
    {Fixture f(true);f.body.instructions[f.compare].ops[1]=Value::make(ValueKind::Integer,1);reject(f);}
    {Fixture f(true);auto& b=f.body.instructions[f.branch];std::swap(b.ops[1],b.ops[2]);reject(f);}
    {Fixture f(false);auto& i=f.body.instructions[f.failed];i.op=Opcode::Jump;i.ops[0]=Value::block(2);reject(f);}
    {Fixture f(false);f.body.instructions[f.provider].ops[0]=Value::symbol(4);reject(f);}
    {Fixture f(false);f.body.instructions[f.branch].ops[0]=Value::make(ValueKind::Integer,0);reject(f);}
    {Fixture f(false);f.body.instructions.back().ops[0]=Value::temp(f.body.instructions[f.tag].result);reject(f);}
    {Fixture f(false);f.site.field.instruction=f.failed;reject(f);}
    // A stale advisory dominator row cannot itself establish an edge.
    {Fixture f(false);auto cfg=lower_cfg(f.body);auto dom=dominators(cfg.value.predecessor_offsets,cfg.value.predecessors,{0},Device::cpu);
        auto in=lower_use_def(f.body);auto uses=use_def_cpu(in.value.input,in.value.value_count);
        assert(cfg&&dom&&in&&uses);cfg.value.predecessors[0]=2;
        assert(!observe_native_program_guard_edge(f.body,f.site,f.provider,f.tag,cfg.value,dom.value,in.value,uses.value).observed());++negatives;}
    std::cout<<"normal guard edge 2 positives + "<<negatives<<" mutation refusals PASS\n";
}
