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
    InstId provider,tag,compare=kNoId,branch,failed;
    std::array<NativeProgramGuardRequest,6> requests{};
    Fixture(bool value) {
        const auto u8=Type::scalar(TypeKind::U8),i64=Type::scalar(TypeKind::I64),v=Type::scalar(TypeKind::Void);
        site.caller=4;site.destination=0;site.callee=1;site.boolean_getter=2;site.guard_bit=value?1:0;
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
        for(unsigned i=0;i<requests.size();++i) {
            auto load=make_instruction(Opcode::Load,u8);load.ops[0]=Value::slot(0);
            site.field.instruction=emit(load,u8);requests[i]={site,provider,tag};
        }
        emit(make_instruction(Opcode::Return,v));
    }
    NativeProgramGuardBatch run(bool stale=false) {
        auto cfg=lower_cfg(body);assert(cfg);
        auto dom=dominators(cfg.value.predecessor_offsets,cfg.value.predecessors,{cfg.value.entry},Device::cpu);assert(dom);
        auto in=lower_use_def(body);assert(in);auto uses=use_def_cpu(in.value.input,in.value.value_count);assert(uses);
        if(stale)cfg.value.predecessors[0]=2;
        return observe_native_program_guard_batch(body,site.caller,requests,cfg.value,dom.value,in.value,uses.value);
    }
};
}
int main(){
    // Independent distinct read identities, not reuse of the first result.
    for(bool value:{false,true}) {
        Fixture f(value);auto r=f.run();
        assert(!r.error&&r.graph_builds==1&&r.guard_checks==6&&r.reuses==5);
        for(unsigned j=0;j<r.rows.size();++j) {
            const auto& x=r.rows[j];
            assert(x.observed()&&x.read==f.requests[j].site.field.instruction&&
                x.branch==f.branch&&x.compare==f.compare&&x.blocks==3&&x.edges==2);
        }
    }
    const auto mixed=[](Fixture& f,unsigned bad){
        auto r=f.run();assert(!r.error&&r.graph_builds==1&&r.guard_checks==6);
        for(unsigned j=0;j<r.rows.size();++j)assert(r.rows[j].observed()==(j!=bad));
    };
    {Fixture f(true);f.requests[2].site.guard_bit=0;mixed(f,2);}
    {Fixture f(false);f.requests[3].provider=f.tag;mixed(f,3);}
    {Fixture f(false);f.requests[4].site.field.instruction=f.failed;mixed(f,4);}
    {Fixture f(false);f.requests[1].site.caller=5;auto r=f.run();assert(r.error&&!r.graph_builds&&!r.guard_checks&&!r.reuses);}
    {Fixture f(false);f.requests[1].site.field.instruction=f.requests[0].site.field.instruction;
        auto r=f.run();assert(r.error&&!r.graph_builds&&!r.guard_checks&&!r.reuses);}
    {Fixture f(false);auto r=f.run(true);assert(r.error&&r.graph_builds==1&&r.guard_checks==6&&!r.reuses);
        for(const auto& x:r.rows)assert(!x.observed());}
    // Real same-body mutation between calls must construct a new graph.
    {Fixture f(false);auto a=f.run();assert(!a.error&&a.rows[0].observed());
        auto& br=f.body.instructions[f.branch];std::swap(br.ops[1],br.ops[2]);
        auto b=f.run();assert(b.graph_builds==1&&b.guard_checks==6);
        for(const auto& x:b.rows)assert(!x.observed());}
    std::cout<<"normal guard graph batch two shapes + seven identity/mutation controls\n";
}
