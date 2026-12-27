#pragma once
#include "gpu_compile/native_program_facts.hpp"
#include "gpu_compile/lowir_use_def.hpp"
#include "gpu_compile/lowir_call_argument_origins.hpp"
#include <array>

namespace cxc { namespace gpu_compile {

// Only the actual selected tag member read + local spill, on normal
// completion. No whole-object read, write effect rewrite or caller transfer.
struct NativeProgramTagRead {
    const char* error="definition";
    lowir::InstId load=lowir::kNoId,returned=lowir::kNoId;
    lowir::SymbolId symbol=lowir::kNoId;
    unsigned offset=0,width=0;
    unsigned covered_instructions=0,covered_uses=0;
    bool observed() const {return error==nullptr;}
};
inline NativeProgramTagRead observe_native_program_tag_read(const lowir::Program& p,
        lowir::SymbolId symbol,const LowirUseDef& input,const UseDefIndex& uses) {
    using namespace lowir;
    const auto fail=[](const char* why){NativeProgramTagRead r;r.error=why;return r;};
    if(symbol>=p.symbols.size())return fail("definition");
    const auto& s=p.symbols[symbol];
    if(s.kind!=SymbolKind::FunctionDefinition||s.detail>=p.functions.size())return fail("definition");
    const auto& f=p.functions[s.detail];if(!f.body||f.signature>=p.signatures.size())return fail("definition");
    const auto& sig=p.signatures[f.signature];const auto& b=*f.body;
    const auto ptr=p.pointer_type(),u8=Type::scalar(TypeKind::U8);
    if(p.target!=target_model::Target::Linux||ptr.pointer_bytes()!=8||sig.result!=u8||
        sig.parameter_count!=1||sig.first_parameter>=p.parameters.size()||
        p.parameters_of(sig)[0].type!=ptr||p.parameters_of(sig)[0].pass!=ir_model::PPM_DIRECT||
        b.parameter_count!=1||b.pointer_type()!=ptr||b.temps.size()!=4||
        b.temps[0].type!=ptr||b.temps[0].def!=kNoId)return fail("signature");
    if(b.instructions.size()!=5||b.blocks.size()!=1||b.layout.size()!=1||b.layout[0]!=0||
        b.slots.size()!=1||b.slots[0].type!=ptr||b.slots[0].kind!=SlotKind::Plain||
        !b.operands.empty()||!b.argument_facts.empty()||!b.code_labels.empty())return fail("body");
    std::array<InstId,5> order{};std::array<unsigned,5> position{};position.fill(5);
    auto at=b.blocks[0].first;
    for(unsigned i=0;i<5;++i) {
        if(at>=5||position[at]!=5)return fail("order");
        order[i]=at;position[at]=i;
        if(i==4&&(at!=b.blocks[0].last||b.instructions[at].next!=kNoId))return fail("order");
        if(i<4&&at==b.blocks[0].last)return fail("order");
        at=b.instructions[at].next;
    }
    const auto none=[](const Value& v){return v.kind==ValueKind::None;};
    const auto plain=[&](const Instruction& i,uint8_t flags) {
        return i.sub==0&&!(i.flags&~flags)&&i.order==MemoryOrder::Relaxed&&
            !i.extra_count&&!i.immediate&&none(i.ops[2]);
    };
    const auto result=[&](const Instruction& i,InstId def,Type type) {
        return i.result>0&&i.result<b.temps.size()&&b.temps[i.result].def==def&&b.temps[i.result].type==type;
    };
    const auto& spill=b.instructions[order[0]];const auto& base=b.instructions[order[1]];
    const auto& idx=b.instructions[order[2]];const auto& load=b.instructions[order[3]];
    const auto& ret=b.instructions[order[4]];
    if(spill.op!=Opcode::Store||spill.type!=ptr||spill.result!=kNoId||!plain(spill,IF_TYPED)||
        !(spill.ops[0]==Value::temp(0))||!(spill.ops[1]==Value::slot(0))||
        base.op!=Opcode::Load||base.type!=ptr||!plain(base,IF_TYPED)||!result(base,order[1],ptr)||
        !(base.ops[0]==Value::slot(0))||!none(base.ops[1]))return fail("receiver");
    if(idx.op!=Opcode::Index||idx.type!=Type::scalar(TypeKind::I8)||idx.sub!=ir_model::IPK_FIELD||
        idx.index_bounds()!=IndexBounds::InBounds||idx.flags||idx.extra_count||idx.immediate||
        !result(idx,order[2],ptr)||!(idx.ops[0]==Value::temp(base.result))||
        !idx.ops[1].is(ValueKind::Integer)||idx.ops[1].index>=b.literals.size()||
        b.literals[idx.ops[1].index].high||b.literals[idx.ops[1].index].low!=16||!none(idx.ops[2]))
        return fail("tag-address");
    if(load.op!=Opcode::Load||load.type!=u8||!plain(load,IF_TYPED)||!result(load,order[3],u8)||
        !(load.ops[0]==Value::temp(idx.result))||!none(load.ops[1]))return fail("tag-read");
    if(ret.op!=Opcode::Return||ret.type!=u8||ret.result!=kNoId||!plain(ret,0)||
        !(ret.ops[0]==Value::temp(load.result))||!none(ret.ops[1]))return fail("return");
    if(input.instruction_ids.size()!=5||input.value_count!=4||input.parameter_ids.size()!=1||
        input.parameter_ids[0]!=0||input.input.definitions.size()!=5||uses.uses.size()!=4)return fail("use-def");
    unsigned u=0;std::array<unsigned,4> defs{};
    for(unsigned k=0;k<5;++k) {
        const auto& i=b.instructions[order[k]];
        if(input.instruction_ids[k]!=order[k]||input.input.definitions[k]!=i.result)return fail("use-def");
        if(i.result!=kNoId&&(i.result==0||i.result>=4||++defs[i.result]!=1))return fail("use-def");
        for(auto v:i.ops)if(v.is(ValueKind::Temp)) {
            if(u>=uses.uses.size()||v.index>=4)return fail("use-def");
            const auto& use=uses.uses[u++];const auto def=b.temps[v.index].def;
            if(use.value_id!=v.index||use.instruction_id!=k||
                (v.index==0?use.defining_instruction_id!=use_def_unresolved:
                 def>=5||position[def]>=k||use.defining_instruction_id!=position[def]))return fail("use-def");
        }
    }
    if(u!=4||defs[1]!=1||defs[2]!=1||defs[3]!=1)return fail("use-def");
    NativeProgramTagRead out;out.error=nullptr;out.load=order[3];out.returned=order[4];
    out.covered_instructions=5;out.covered_uses=u;out.symbol=symbol;out.offset=16;out.width=1;return out;
}

// Reconcile the actual argument-origin row with the actual direct call and
// the single owner address operand. This does not reason about CFG order.
inline bool observe_native_program_tag_owner_call(const lowir::Program& program,
        const lowir::FunctionBody& body,const NativeProgramReadSite& r,
        const LowirCallArgumentOrigin& arg,const LowirUseDef& input,const UseDefIndex& uses) {
    using namespace lowir;
    if(arg.caller!=r.caller||arg.callee!=r.boolean_getter||arg.ordinal||
        arg.target_kind!=LowirCallTargetKind::defined_function||arg.unknown||
        arg.origins.size()!=1||arg.origins[0].kind!=PointerOriginKind::slot||
        arg.origins[0].id!=r.destination||arg.temp>=body.temps.size()||
        arg.instruction>=body.instructions.size()||r.destination>=body.slots.size()||
        body.slots[r.destination].kind!=SlotKind::Plain||body.slots[r.destination].type!=Type::object(24,3)||
        body.temps[arg.temp].type!=program.pointer_type()||r.boolean_getter>=program.symbols.size())return false;
    const auto& symbol=program.symbols[r.boolean_getter];
    if(symbol.kind!=SymbolKind::FunctionDefinition||symbol.detail>=program.functions.size())return false;
    const auto& definition=program.functions[symbol.detail];
    if(!definition.body||definition.signature>=program.signatures.size())return false;
    const auto& ci=body.instructions[arg.instruction];
    if(ci.op!=Opcode::Call||ci.sub||!ci.ops[0].is(ValueKind::Symbol)||ci.ops[0].index!=r.boolean_getter||
        ci.extra_count!=1||ci.extra_first>=body.operands.size()||
        !(body.operands[ci.extra_first]==Value::temp(arg.temp))||!(arg.argument==Value::temp(arg.temp))||
        ci.result>=body.temps.size()||body.temps[ci.result].def!=arg.instruction||
        body.temps[ci.result].type!=Type::scalar(TypeKind::U8))return false;
    if((ci.flags&IF_SIGNATURE)!=0&&(ci.immediate<0||uint64_t(ci.immediate)>=program.signatures.size()))return false;
    const auto* sig=program.call_boundary(ci);
    if(!sig||sig->parameter_count!=1||sig->first_parameter>=program.parameters.size()||
        sig->result!=Type::scalar(TypeKind::U8)||program.parameters_of(*sig)[0].type!=program.pointer_type()||
        program.parameters_of(*sig)[0].pass!=ir_model::PPM_DIRECT)return false;
    const auto def=body.temps[arg.temp].def;
    if(def>=body.instructions.size())return false;
    const auto& addr=body.instructions[def];
    if(addr.op!=Opcode::Addr||addr.type!=program.pointer_type()||addr.result!=arg.temp||
        !addr.ops[0].is(ValueKind::Slot)||addr.ops[0].index!=r.destination||addr.flags||addr.extra_count||
        addr.ops[1].kind!=ValueKind::None||addr.ops[2].kind!=ValueKind::None)return false;
    unsigned references=0;
    for(const auto& u:uses.uses)if(u.value_id==arg.temp) {
        if(u.instruction_id>=input.instruction_ids.size()||u.defining_instruction_id>=input.instruction_ids.size()||
            input.instruction_ids[u.instruction_id]!=arg.instruction||
            input.instruction_ids[u.defining_instruction_id]!=def)return false;
        ++references;
    }
    return references==1;
}

} }
