// SPDX-License-Identifier: Apache-2.0
#include "gpu_compile/native_program_tag_read.hpp"
#include "lowir/builder.h"
#include <cassert>
#include <iostream>
using namespace lowir;
using namespace cxc::gpu_compile;
namespace {
struct Fixture {
    Program p; SymbolId symbol;FunctionBody* body;
    Fixture() {
        const auto ptr=p.pointer_type(),u8=Type::scalar(TypeKind::U8);
        Parameter self{};self.type=ptr;p.parameters={self};
        Signature sig{};sig.result=u8;sig.parameter_count=1;p.signatures.push_back(sig);
        Function f{};f.signature=0;f.body=std::make_unique<FunctionBody>();body=f.body.get();
        Symbol s{};s.kind=SymbolKind::FunctionDefinition;s.detail=p.functions.size();
        symbol=p.symbols.size();p.symbols.push_back(s);p.functions.push_back(std::move(f));
        auto& b=*body;b.parameter_count=1;b.temps={{0,ptr,kNoId,TempKind::Plain}};
        Slot slot{};slot.type=ptr;slot.kind=SlotKind::Plain;b.slots={slot};b.literals={{16,0},{8,0}};
        const auto append=[&](Instruction i,Type t=Type::scalar(TypeKind::Void)){
            auto at=InstId(b.instructions.size());if(at)b.instructions.back().next=at;
            if(!t.is_void()){i.result=TempId(b.temps.size());b.temps.push_back({0,t,at,TempKind::Plain});}
            b.instructions.push_back(i);return at;
        };
        auto st=make_instruction(Opcode::Store,ptr);st.ops[0]=Value::temp(0);st.ops[1]=Value::slot(0);append(st);
        auto ld=make_instruction(Opcode::Load,ptr);ld.ops[0]=Value::slot(0);append(ld,ptr);
        auto idx=make_instruction(Opcode::Index,Type::scalar(TypeKind::I8));idx.ops[0]=Value::temp(1);
        idx.ops[1]=Value::make(ValueKind::Integer,0);idx.sub=ir_model::IPK_FIELD;idx.set_index_bounds(IndexBounds::InBounds);append(idx,ptr);
        ld=make_instruction(Opcode::Load,u8);ld.ops[0]=Value::temp(2);append(ld,u8);
        auto ret=make_instruction(Opcode::Return,u8);ret.ops[0]=Value::temp(3);append(ret);
        Block block{};block.first=0;block.last=4;b.blocks={block};b.layout={0};
    }
    NativeProgramTagRead run() {
        auto in=lower_use_def(*body);assert(in);auto uses=use_def_cpu(in.value.input,in.value.value_count);assert(uses);
        return observe_native_program_tag_read(p,symbol,in.value,uses.value);
    }
};
}
int main() {
    Fixture actual;auto good=actual.run();assert(good.observed()&&good.load==3&&good.returned==4&&good.covered_instructions==5&&good.covered_uses==4);
    unsigned negatives=0;
    const auto reject=[&](Fixture& f){auto r=f.run();assert(!r.observed()&&r.load==kNoId&&r.returned==kNoId);++negatives;};
    {Fixture f;f.p.signatures[0].result=Type::scalar(TypeKind::I64);reject(f);}
    {Fixture f;f.body->instructions[0].ops[1]=Value::temp(0);reject(f);}
    {Fixture f;f.body->instructions[1].flags=IF_VOLATILE;reject(f);}
    {Fixture f;f.body->instructions[2].ops[1]=Value::make(ValueKind::Integer,1);reject(f);}
    {Fixture f;f.body->instructions[2].set_index_bounds(IndexBounds::None);reject(f);}
    {Fixture f;f.body->instructions[3].op=Opcode::Store;reject(f);}
    {Fixture f;f.body->instructions[3].type=Type::scalar(TypeKind::I64);reject(f);}
    {Fixture f;f.body->instructions[4].ops[0]=Value::temp(2);reject(f);}
    {Fixture f;f.body->instructions[2].op=Opcode::Copy;reject(f);}
    {Fixture f;auto in=lower_use_def(*f.body);assert(in);auto uses=use_def_cpu(in.value.input,in.value.value_count);assert(uses);
        uses.value.uses[0].value_id=2;assert(!observe_native_program_tag_read(f.p,f.symbol,in.value,uses.value).observed());++negatives;}
    // Exact logical caller arg0 from a new fixed 24/8 owner slot; a genuinely
    // observed origin is still checked against the real Addr and use-def.
    FunctionBody caller;Slot owner{};owner.kind=SlotKind::Plain;owner.type=Type::object(24,3);caller.slots={owner};
    const auto ptr=actual.p.pointer_type(),u8=Type::scalar(TypeKind::U8);
    auto addr=make_instruction(Opcode::Addr,ptr);addr.ops[0]=Value::slot(0);addr.result=0;addr.next=1;
    auto call=make_instruction(Opcode::Call,u8);call.ops[0]=Value::symbol(actual.symbol);call.result=1;call.extra_count=1;call.next=2;
    auto ret=make_instruction(Opcode::Return,u8);ret.ops[0]=Value::temp(1);
    caller.instructions={addr,call,ret};caller.operands={Value::temp(0)};
    caller.temps={{0,ptr,0,TempKind::Plain},{0,u8,1,TempKind::Plain}};
    Block block{};block.first=0;block.last=2;caller.blocks={block};caller.layout={0};
    NativeProgramReadSite site;site.caller=17;site.boolean_getter=actual.symbol;site.destination=0;
    LowirCallArgumentOrigin origin;origin.caller=site.caller;origin.callee=actual.symbol;origin.instruction=1;
    origin.target_kind=LowirCallTargetKind::defined_function;origin.argument=Value::temp(0);
    origin.temp=0;origin.unknown=false;origin.origins={{PointerOriginKind::slot,0}};
    auto bind=[&](){auto in=lower_use_def(caller);assert(in);auto uses=use_def_cpu(in.value.input,in.value.value_count);assert(uses);
        return observe_native_program_tag_owner_call(actual.p,caller,site,origin,in.value,uses.value);};
    assert(bind());origin.unknown=true;assert(!bind());++negatives;origin.unknown=false;
    origin.origins[0].id=1;assert(!bind());++negatives;origin.origins[0].id=0;
    caller.slots[0].type=Type::object(16,3);assert(!bind());++negatives;caller.slots[0].type=Type::object(24,3);
    caller.instructions[2].ops[0]=Value::temp(0);assert(!bind());++negatives;
    caller.instructions[2].ops[0]=Value::temp(1);assert(bind());
    std::cout<<"tag accessor and owner call 2 positive shapes + "<<negatives<<" mutation refusals PASS\n";
}
