// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_program_provider_writes.hpp"
#include "lowir/builder.h"
#include <cassert>
#include <iostream>
using namespace lowir;
using namespace cxc::gpu_compile;
namespace {
struct Fixture {
    Program program;
    NativeProgramProviderSite site;
    FunctionBody* body=nullptr;
    Fixture(bool error,uint64_t enumeration=0) {
        const auto ptr=program.pointer_type(),i64=Type::scalar(TypeKind::I64),u8=Type::scalar(TypeKind::U8);
        Parameter result{};result.type=ptr;result.pass=ir_model::PPM_INDIRECT_RESULT;
        result.alias=ir_model::PALM_EXCLUSIVE_RESULT;result.object_bytes=24;
        Parameter value{};value.type=i64;program.parameters={result,value};
        Signature sig{};sig.result=Type::scalar(TypeKind::Void);sig.first_parameter=0;sig.parameter_count=2;
        program.signatures.push_back(sig);
        Function f{};f.signature=0;f.body=std::make_unique<FunctionBody>();
        body=f.body.get();auto& b=*body;
        Symbol s{};s.kind=SymbolKind::FunctionDefinition;s.detail=program.functions.size();
        site.symbol=program.symbols.size();program.symbols.push_back(s);program.functions.push_back(std::move(f));
        site.error=error;site.enum_bits=enumeration;site.parameter=0;
        b.parameter_count=2;b.temps={{0,ptr,kNoId,TempKind::Plain},{0,i64,kNoId,TempKind::Plain}};
        Slot slot{};slot.type=i64;slot.kind=SlotKind::Plain;b.slots={slot};
        b.literals={{0,0},{8,0},{16,0},{enumeration,0},{1,0}};
        auto lit=[](unsigned n){return Value::make(ValueKind::Integer,n);};
        const auto append=[&](Instruction i,Type type=Type::scalar(TypeKind::Void)){
            const auto at=InstId(b.instructions.size());
            if(at)b.instructions.back().next=at;
            if(!type.is_void()) {
                i.result=TempId(b.temps.size());
                b.temps.push_back({0,type,at,TempKind::Plain});
            }
            b.instructions.push_back(i);return at;
        };
        const auto store=[&](Type type,Value val,Value dst) {
            auto i=make_instruction(Opcode::Store,type);i.ops[0]=val;i.ops[1]=dst;return append(i);
        };
        const auto index=[&](Value parent,unsigned offset){
            auto i=make_instruction(Opcode::Index,Type::scalar(TypeKind::I8));i.ops[0]=parent;i.ops[1]=lit(offset);
            i.sub=ir_model::IPK_FIELD;i.set_index_bounds(IndexBounds::InBounds);
            return Value::temp(b.instructions[append(i,ptr)].result);
        };
        store(i64,Value::temp(1),Value::slot(0));
        auto ld=make_instruction(Opcode::Load,i64);ld.ops[0]=Value::slot(0);
        site.source_temp=b.instructions[append(ld,i64)].result;
        const auto root=index(Value::temp(0),0),active=index(root,0);
        const auto observe=[&](Type type,Value val,Value address,unsigned offset,unsigned width,unsigned depth){
            site.stores[site.count++]={store(type,val,address),offset,width,depth};
        };
        if(error) {
            const auto kind=index(active,0),payload=index(active,1);
            observe(u8,lit(3),kind,0,1,3);observe(i64,Value::temp(site.source_temp),payload,8,8,3);
        }else observe(i64,Value::temp(site.source_temp),active,0,8,2);
        observe(u8,lit(error?0:4),index(Value::temp(0),2),16,1,1);
        append(make_instruction(Opcode::Return,Type::scalar(TypeKind::Void)));
        Block block{};block.first=0;block.last=b.instructions.size()-1;b.blocks={block};b.layout={0};
    }
    NativeProgramProviderWrites run() {
        auto in=lower_use_def(*body);assert(in);
        auto uses=use_def_cpu(in.value.input,in.value.value_count);assert(uses);
        return observe_native_program_provider_writes(program,site,in.value,uses.value);
    }
};
}
int main() {
    for(bool error:{false,true}) {
        Fixture f(error,error?7:0);
        auto actual=f.run();
        assert(actual.observed()&&actual.regions==(error?3:2)&&actual.covered_instructions==(error?11:8)&&
            actual.covered_uses==(error?10:7)&&actual.returned==f.body->blocks[0].last);
    }
    unsigned negatives=0;
    const auto reject=[&](Fixture& f){auto r=f.run();assert(!r.observed()&&!r.regions&&r.returned==kNoId);++negatives;};
    {Fixture f(true,7);f.program.parameters[0].object_bytes=16;reject(f);}
    {Fixture f(true,7);f.program.parameters[0].alias=ir_model::PALM_DEFAULT;reject(f);}
    {Fixture f(true,7);f.body->instructions[0].ops[0]=Value::temp(0);reject(f);}
    {Fixture f(true,7);f.body->instructions[1].flags=IF_VOLATILE;reject(f);}
    {Fixture f(true,7);f.site.stores[1].offset=0;reject(f);}
    {Fixture f(true,7);f.body->instructions[f.site.stores[1].instruction].type=Type::scalar(TypeKind::I32);reject(f);}
    {Fixture f(true,7);f.body->instructions[f.site.stores[1].instruction].ops[0]=Value::temp(1);reject(f);}
    {Fixture f(true,7);f.site.enum_bits=8;reject(f);}
    {Fixture f(true,7);f.body->instructions[f.site.stores[2].instruction].ops[0]=Value::make(ValueKind::Integer,4);reject(f);}
    {Fixture f(true,7);f.body->instructions[2].op=Opcode::Copy;reject(f);}
    {Fixture f(true,7);f.body->instructions[2].ops[0]=Value::temp(1);reject(f);}
    {Fixture f(true,7);f.body->instructions.back().ops[0]=Value::temp(0);reject(f);}
    {Fixture f(true,7);f.body->instructions[4].ops[1]=Value::make(ValueKind::Integer,1);reject(f);}
    {Fixture f(true,7);auto in=lower_use_def(*f.body);assert(in);auto uses=use_def_cpu(in.value.input,in.value.value_count);assert(uses);
        uses.value.uses[0].value_id=0;assert(!observe_native_program_provider_writes(f.program,f.site,in.value,uses.value).observed());++negatives;}
    std::cout<<"provider writes two positive shapes and "<<negatives<<" mutation refusals PASS\n";
}
