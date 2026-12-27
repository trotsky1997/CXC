// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_program_caller_memory.hpp"
#include "lowir/builder.h"
#include <cassert>
#include <iostream>
using namespace lowir;
using namespace cxc::gpu_compile;
namespace {
struct Fixture {
    Program p;FunctionBody b;NativeProgramCallerMemoryInput sites{};
    SymbolId provider,tag;
    Fixture() {
        const auto ptr=p.pointer_type(),i64=Type::scalar(TypeKind::I64),u8=Type::scalar(TypeKind::U8),v=Type::scalar(TypeKind::Void);
        Parameter dst{};dst.type=ptr;dst.pass=ir_model::PPM_INDIRECT_RESULT;dst.alias=ir_model::PALM_EXCLUSIVE_RESULT;dst.object_bytes=24;
        Parameter value{};value.type=i64;Parameter self{};self.type=ptr;p.parameters={dst,value,self};
        Signature ps{};ps.result=v;ps.parameter_count=2;Signature ts{};ts.result=u8;ts.first_parameter=2;ts.parameter_count=1;p.signatures={ps,ts};
        auto symbol=[&](SignatureId sig) {
            Symbol s{};s.kind=SymbolKind::FunctionDefinition;s.detail=p.functions.size();auto id=SymbolId(p.symbols.size());
            p.symbols.push_back(s);Function f{};f.signature=sig;f.body=std::make_unique<FunctionBody>();p.functions.push_back(std::move(f));return id;
        };
        provider=symbol(0);tag=symbol(1);
        Slot slot{};slot.kind=SlotKind::Plain;slot.type=Type::object(24,3);b.slots.resize(4,slot);
        b.literals={{0,0},{8,0},{42,0}};
        auto append=[&](Instruction i,Type result=Type::scalar(TypeKind::Void)) {
            auto at=InstId(b.instructions.size());if(at)b.instructions.back().next=at;
            if(!result.is_void()){i.result=TempId(b.temps.size());b.temps.push_back({0,result,at,TempKind::Plain});}
            b.instructions.push_back(i);return at;
        };
        auto root=[&](SlotId s) {
            auto a=make_instruction(Opcode::Addr,ptr);a.ops[0]=Value::slot(s);return Value::temp(b.instructions[append(a,ptr)].result);
        };
        auto call=[&](SlotId s,bool is_tag) {
            auto a=root(s);auto ci=make_instruction(Opcode::Call,is_tag?u8:v);ci.ops[0]=Value::symbol(is_tag?tag:provider);
            ci.extra_first=b.operands.size();ci.extra_count=is_tag?1:2;b.operands.push_back(a);
            if(!is_tag)b.operands.push_back(Value::make(ValueKind::Integer,2));return append(ci,is_tag?u8:v);
        };
        unsigned n=0;
        for(unsigned s=0;s<4;++s) {
            auto rc=call(s,false),tc=call(s,true);
            for(unsigned j=0;j<(s<2?1u:2u);++j) {
                auto address=root(s);const unsigned depth=s<2?2:3,offset=j*8,width=s>=2&&!j?1:8;
                for(unsigned k=0;k<depth;++k) {
                    auto i=make_instruction(Opcode::Index,Type::scalar(TypeKind::I8));i.sub=ir_model::IPK_FIELD;
                    i.set_index_bounds(IndexBounds::InBounds);i.ops[0]=address;i.ops[1]=Value::make(ValueKind::Integer,k+1==depth?j:0);
                    address=Value::temp(b.instructions[append(i,ptr)].result);
                }
                auto ld=make_instruction(Opcode::Load,width==1?u8:i64);ld.ops[0]=address;
                auto at=append(ld,ld.type);
                NativeProgramReadSite row;row.caller=77;row.callee=provider;row.boolean_getter=tag;
                row.destination=s;row.guard_bit=s<2?1:0;row.field={at,offset,width,depth};
                sites[n++]={row,rc,tc};
            }
        }
        append(make_instruction(Opcode::Return,v));Block block{};block.first=0;block.last=b.instructions.size()-1;b.blocks={block};b.layout={0};
    }
    NativeProgramCallerMemory run(unsigned mutation=0) {
        auto cfg=lower_cfg(b);if(!cfg)return {};
        auto in=lower_use_def(b);assert(in);auto uses=use_def_cpu(in.value.input,in.value.value_count);assert(uses);
        auto origins=analyze_lowir_pointer_origins(b,Device::cpu,128);if(!origins)return {};
        if(mutation==1)origins.value.rows[0].unknown=true;
        if(mutation==2)origins.value.rows[0].origins.push_back({PointerOriginKind::slot,1});
        if(mutation==3)origins.value.rows[0].origins[0].id=1;
        if(mutation==4)uses.value.uses[0].value_id=1;
        return observe_native_program_caller_memory(p,b,sites,cfg.value,in.value,uses.value,origins.value);
    }
};
}
int main() {
    Fixture f;auto r=f.run();assert(r.observed()&&r.owners==4&&r.calls==8&&r.reads==6&&r.pointer_temps==30&&r.address_roots==14&&r.indices==16);
    unsigned negatives=0;const auto reject=[&](Fixture& f,unsigned m=0){auto r=f.run(m);assert(!r.observed()&&!r.pointer_temps);++negatives;};
    {Fixture x;x.b.slots[0].type=Type::object(16,3);reject(x);}
    {Fixture x;x.b.instructions[0].ops[0]=Value::slot(1);reject(x);}
    {Fixture x;x.p.parameters[0].object_bytes=16;reject(x);}
    {Fixture x;x.b.operands[1]=Value::temp(0);reject(x);}
    {Fixture x;x.sites[2].site.field.depth=2;reject(x);}
    {Fixture x;x.sites[3].site.field.offset=0;reject(x);}
    {Fixture x;x.b.instructions[x.sites[0].site.field.instruction].op=Opcode::Store;reject(x);}
    {Fixture x;x.b.instructions.back().ops[0]=Value::temp(0);reject(x);}
    {Fixture x;x.b.instructions.back().op=Opcode::Jump;x.b.instructions.back().ops[0]=Value::block(0);reject(x);}
    {Fixture x;x.b.instructions.back().op=Opcode::StackRestore;reject(x);}
    {Fixture x;x.b.instructions.back().op=Opcode::Call;reject(x);}
    for(unsigned m=1;m<=4;++m){Fixture x;reject(x,m);}
    std::cout<<"caller memory closure 1 positive + "<<negatives<<" mutation refusals PASS\n";
}
