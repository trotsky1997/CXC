// SPDX-License-Identifier: Apache-2.0
// Concrete typed FunctionBody structural/identity mutation controls.
// No full Program source proof or executable target is synthesized.
#include "gpu_compile/native_program_closed_no_unwind.hpp"
#include "lowir/builder.h"
#include <cassert>
#include <iostream>
using namespace lowir;
using namespace cxc::gpu_compile;
using namespace cxc::gpu_compile::closed_no_unwind_detail;
namespace {
struct Fixture {
    FunctionBody body;
    LowirFunctionFacts facts;
    std::array<NativeProgramCallEffectRow,8> calls{};
    void append(Instruction i) {
        const auto at=InstId(body.instructions.size());
        if(at)body.instructions.back().next=at;
        body.instructions.push_back(i);facts.use_def_input.instruction_ids.push_back(at);
    }
    explicit Fixture(bool caller=false) {
        facts.cfg_stage.state=facts.use_def_stage.state=FactState::computed;
        facts.cfg_stage.completed=facts.use_def_stage.completed=true;
        if(caller)for(unsigned i=0;i<calls.size();++i) {
            auto ins=make_instruction(Opcode::Call,Type::scalar(TypeKind::Void));
            ins.ops[0]=Value::symbol(i+1);calls[i].call=i;calls[i].callee=i+1;append(ins);
        }else {
            append(make_instruction(Opcode::Store,Type::scalar(TypeKind::I64)));
            append(make_instruction(Opcode::Load,Type::scalar(TypeKind::I64)));
            append(make_instruction(Opcode::Index,Type::scalar(TypeKind::I8)));
        }
        append(make_instruction(Opcode::Return,Type::scalar(TypeKind::Void)));
        Block b{};b.first=0;b.last=body.instructions.size()-1;body.blocks={b};body.layout={0};
        facts.cfg.block_ids=body.layout;
    }
};
struct LexicalFixture {
    FunctionBody body;
    NativeProgramNormalRegions normal;
    NativeProgramLexicalLocal local;
    LexicalFixture() {
        normal.error=nullptr;normal.caller=4;normal.owners[0].slot=0;
        auto& o=normal.owners[0];o.provider=1;o.provider_call=1;o.tag_call=3;
        local.caller=4;local.callee=1;local.slot=0;local.ordinal=0;
        local.start_block=local.end_block=0;local.last=1;local.source_identity=true;
        local.destructor_checks=3;
        Slot s{};s.type=Type::object(24,3);s.kind=SlotKind::Plain;body.slots.push_back(s);
        const auto ptr=body.pointer_type();
        body.temps.push_back({0,ptr,0,TempKind::Plain});
        auto a=make_instruction(Opcode::Addr,ptr);a.ops[0]=Value::slot(0);a.result=0;a.next=1;
        auto c=make_instruction(Opcode::Call,Type::scalar(TypeKind::Void));c.ops[0]=Value::symbol(1);
        c.extra_count=2;c.extra_first=0;c.next=2;
        auto b=a;b.result=kNoId;b.next=3;
        auto t=c;t.ops[0]=Value::symbol(5);t.next=kNoId;
        body.instructions={a,c,b,t};body.operands={Value::temp(0),Value::make(ValueKind::Integer,0)};
        Block block{};block.first=0;block.last=3;body.blocks={block};body.layout={0};
    }
    bool run(){return lexical_interval(body,local,normal);}
};
}
int main(){
    Fixture leaf;auto l=placed(leaf.body,leaf.facts);assert(l.observed()&&l.instructions==4&&!l.calls);
    Fixture caller(true);auto c=placed(caller.body,caller.facts,&caller.calls);
    assert(c.observed()&&c.instructions==9&&c.calls==8);
    unsigned blocked=0;
    auto reject_leaf=[&](auto change){Fixture x;change(x);auto r=placed(x.body,x.facts);assert(!r.observed()&&!r.instructions&&!r.calls);++blocked;};
    auto reject_caller=[&](auto change){Fixture x(true);change(x);auto r=placed(x.body,x.facts,&x.calls);assert(!r.observed()&&!r.instructions&&!r.calls);++blocked;};
    reject_leaf([](auto& x){x.body.instructions[1].op=Opcode::Throw;});
    reject_leaf([](auto& x){x.body.instructions[1].op=Opcode::EhCleanup;});
    reject_leaf([](auto& x){x.body.instructions[1].op=Opcode::Call;});
    reject_leaf([](auto& x){x.facts.use_def_stage.completed=false;});
    reject_leaf([](auto& x){x.body.instructions[0].next=0;});
    reject_leaf([](auto& x){x.body.instructions.push_back(x.body.instructions[0]);});
    reject_leaf([](auto& x){x.body.blocks.push_back(x.body.blocks[0]);});
    reject_caller([](auto& x){x.body.instructions[2].ops[0]=Value::temp(0);});
    reject_caller([](auto& x){x.body.instructions[2].ops[0]=Value::symbol(99);});
    reject_caller([](auto& x){x.calls[2]=x.calls[1];});
    reject_caller([](auto& x){x.body.instructions[2].op=Opcode::Throw;});
    reject_caller([](auto& x){x.body.instructions[2].op=Opcode::EhCleanup;});
    reject_caller([](auto& x){x.body.instructions[2].op=Opcode::Store;});
    reject_caller([](auto& x){x.facts.use_def_input.instruction_ids[2]=1;});
    LexicalFixture x;assert(x.run());
    auto reject_lexical=[&](auto change){LexicalFixture y;change(y);assert(!y.run());++blocked;};
    reject_lexical([](auto& y){y.local.source_identity=false;});
    reject_lexical([](auto& y){y.local.destructor_checks=2;});
    reject_lexical([](auto& y){y.local.destructor_symbols[0]=2;});
    reject_lexical([](auto& y){y.local.cleanup_after=1;});
    reject_lexical([](auto& y){y.local.full_expression_region=true;});
    reject_lexical([](auto& y){y.local.destroyed=true;});
    reject_lexical([](auto& y){y.body.instructions[1].ops[0]=Value::symbol(9);});
    reject_lexical([](auto& y){y.body.instructions[1].next=kNoId;});
    assert(blocked==22);
    std::cout<<"closed no-unwind placed/source interval sub-predicates 3 controls + "<<blocked<<" refusals; not a full Program proof\n";
}
