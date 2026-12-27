#pragma once
#include "gpu_compile/native_program_facts.hpp"
#include "gpu_compile/lowir_use_def.hpp"
#include <array>

namespace cxc { namespace gpu_compile {
// Only an actual normal completion of this one provider. No caller
// initialization, lexical lifetime, general effect or unwind inference.
struct NativeProgramProviderWrites {
    const char* error="definition";
    lowir::InstId returned=lowir::kNoId;
    lowir::SymbolId symbol=lowir::kNoId;
    bool error_alternative=false;
    std::array<NativeProgramFieldSite,3> stores{};
    unsigned covered_instructions=0, covered_uses=0, regions=0;
    bool observed() const {return error==nullptr;}
};
inline NativeProgramProviderWrites observe_native_program_provider_writes(
        const lowir::Program& p,const NativeProgramProviderSite& site,
        const LowirUseDef& input,const UseDefIndex& uses) {
    using namespace lowir;
    const auto fail=[](const char* why){NativeProgramProviderWrites r;r.error=why;return r;};
    if(site.symbol>=p.symbols.size())return fail("definition");
    const auto& sym=p.symbols[site.symbol];
    if(sym.kind!=SymbolKind::FunctionDefinition||sym.detail>=p.functions.size())return fail("definition");
    const auto& f=p.functions[sym.detail];if(!f.body||f.signature>=p.signatures.size())return fail("definition");
    const auto& sig=p.signatures[f.signature];const auto& b=*f.body;
    const auto i64=Type::scalar(TypeKind::I64),u8=Type::scalar(TypeKind::U8),ptr=p.pointer_type();
    if(!sig.result.is_void()||sig.parameter_count!=2||sig.first_parameter>=p.parameters.size()||
        sig.parameter_count>p.parameters.size()-sig.first_parameter||p.target!=target_model::Target::Linux)
        return fail("signature");
    const auto* args=p.parameters_of(sig);
    if(args[0].pass!=ir_model::PPM_INDIRECT_RESULT||args[0].alias!=ir_model::PALM_EXCLUSIVE_RESULT||
        args[0].type!=ptr||ptr.pointer_bytes()!=8||args[0].object_bytes!=24||
        args[1].pass!=ir_model::PPM_DIRECT||args[1].type!=i64||b.pointer_type()!=ptr||
        b.parameter_count!=2||b.temps.size()!=(site.error?8:6)||b.temps[0].type!=ptr||
        b.temps[1].type!=i64||b.temps[0].def!=kNoId||b.temps[1].def!=kNoId)return fail("signature");
    const unsigned n=site.error?11:8;
    if(b.instructions.size()!=n||b.blocks.size()!=1||b.layout.size()!=1||b.layout[0]!=0||
        b.slots.size()!=1||site.parameter!=0||b.slots[0].type!=i64||
        b.slots[0].kind!=SlotKind::Plain||!b.operands.empty()||!b.argument_facts.empty()||
        !b.code_labels.empty()||site.count!=(site.error?3:2)||(!site.error&&site.enum_bits))return fail("body");
    std::array<unsigned,11> position{};position.fill(n);
    auto id=b.blocks[0].first;
    for(unsigned k=0;k<n;++k) {
        if(id>=n||position[id]!=n)return fail("order");
        position[id]=k;
        if(k+1==n&&(id!=b.blocks[0].last||b.instructions[id].next!=kNoId))return fail("order");
        if(k+1<n&&id==b.blocks[0].last)return fail("order");
        id=b.instructions[id].next;
    }
    std::array<bool,11> covered{};
    const auto mark=[&](InstId at){if(at>=n)return false;covered[at]=true;return true;};
    const auto none=[](const Value& v){return v.kind==ValueKind::None;};
    const auto plain=[&](const Instruction& a,uint8_t flags){
        return a.sub==0&&!(a.flags&~flags)&&a.order==MemoryOrder::Relaxed&&
            !a.extra_count&&!a.immediate&&none(a.ops[2]);
    };
    const auto source=site.source_temp;
    if(source>=b.temps.size()||b.temps[source].type!=i64||b.temps[source].def>=n)return fail("source");
    const auto load_id=b.temps[source].def;
    const auto& ld=b.instructions[load_id];
    const auto spill_id=b.blocks[0].first;const auto& spill=b.instructions[spill_id];
    if(position[load_id]!=1||spill.op!=Opcode::Store||spill.type!=i64||spill.result!=kNoId||
        !plain(spill,IF_TYPED)||!(spill.ops[0]==Value::temp(1))||!(spill.ops[1]==Value::slot(site.parameter))||
        ld.op!=Opcode::Load||ld.type!=i64||ld.result!=source||!plain(ld,IF_TYPED)||
        !(ld.ops[0]==Value::slot(site.parameter))||!none(ld.ops[1])||!mark(spill_id)||!mark(load_id))return fail("source");
    const auto literal=[&](Value v,uint64_t bits){
        return v.is(ValueKind::Integer)&&v.index<b.literals.size()&&
            !b.literals[v.index].high&&b.literals[v.index].low==bits;
    };
    constexpr uint64_t offsets[2][3]={{0,16,0},{0,8,16}};
    constexpr unsigned widths[2][3]={{8,1,0},{1,8,1}},depths[2][3]={{2,1,0},{3,3,1}};
    unsigned previous=position[load_id];
    for(unsigned j=0;j<site.count;++j) {
        const auto& row=site.stores[j];
        if(row.offset!=offsets[site.error][j]||row.width!=widths[site.error][j]||
            row.depth!=depths[site.error][j]||row.instruction>=n||
            position[row.instruction]<=previous||!mark(row.instruction))return fail("region");
        previous=position[row.instruction];const auto& st=b.instructions[row.instruction];
        const bool tag=j+1==site.count;
        if(st.op!=Opcode::Store||st.type!=(row.width==1?u8:i64)||st.result!=kNoId||
            !plain(st,tag?IF_TYPED:0))return fail("store");
        if(row.width==8) {if(!(st.ops[0]==Value::temp(source)))return fail("payload");}
        else if(tag) {if(!literal(st.ops[0],site.error?0:1))return fail("tag");}
        else if(site.enum_bits>255||!literal(st.ops[0],site.enum_bits))return fail("enumerator");
        auto address=st.ops[1];auto before=position[row.instruction];
        for(unsigned depth=0;depth<row.depth;++depth) {
            if(!address.is(ValueKind::Temp)||address.index>=b.temps.size()||
                b.temps[address.index].type!=ptr)return fail("address");
            const auto def=b.temps[address.index].def;
            if(def>=n||position[def]>=before||!mark(def))return fail("address");
            before=position[def];const auto& a=b.instructions[def];
            if(a.result!=address.index||a.op!=Opcode::Index||a.type!=Type::scalar(TypeKind::I8)||
                a.sub!=ir_model::IPK_FIELD||a.index_bounds()!=IndexBounds::InBounds||
                a.flags||a.extra_count||a.immediate||!none(a.ops[2])||
                !literal(a.ops[1],depth?0:row.offset))return fail("address");
            address=a.ops[0];
        }
        if(!(address==Value::temp(0)))return fail("address");
    }
    const auto ret=b.blocks[0].last;const auto& exit=b.instructions[ret];
    if(position[ret]<=previous||exit.op!=Opcode::Return||!exit.type.is_void()||
        exit.result!=kNoId||!plain(exit,0)||!none(exit.ops[0])||!none(exit.ops[1])||!mark(ret))return fail("return");
    for(unsigned k=0;k<n;++k)if(!covered[k])return fail("uncovered");
    // Every actual SSA operand (including the error's shared address prefix)
    // must match the independent use-def input and resulting owner rows.
    if(input.instruction_ids.size()!=n||input.value_count!=b.temps.size()||
        input.parameter_ids.size()!=2||input.parameter_ids[0]!=0||input.parameter_ids[1]!=1||
        input.input.definitions.size()!=n)return fail("use-def");
    unsigned u=0;std::array<unsigned,8> definitions{};
    for(unsigned k=0;k<n;++k) {
        const auto at=input.instruction_ids[k];
        if(at>=n||position[at]!=k)return fail("use-def");
        const auto& a=b.instructions[at];
        if(input.input.definitions[k]!=a.result)return fail("use-def");
        if(a.result!=kNoId) {
            if(a.result<2||a.result>=b.temps.size()||b.temps[a.result].def!=at||++definitions[a.result]!=1)
                return fail("use-def");
        }
        for(auto value:a.ops)if(value.is(ValueKind::Temp)) {
            if(u>=uses.uses.size()||value.index>=b.temps.size())return fail("use-def");
            const auto& use=uses.uses[u++];const auto def=b.temps[value.index].def;
            if(use.value_id!=value.index||use.instruction_id!=k||
                (value.index<2?use.defining_instruction_id!=use_def_unresolved:
                 def>=n||position[def]>=k||use.defining_instruction_id!=position[def]))return fail("use-def");
        }
    }
    if(u!=uses.uses.size())return fail("use-def");
    for(unsigned t=2;t<b.temps.size();++t)if(definitions[t]!=1)return fail("use-def");
    NativeProgramProviderWrites out;out.error=nullptr;out.returned=ret;
    out.covered_instructions=n;out.covered_uses=u;out.regions=site.count;
    out.symbol=site.symbol;out.error_alternative=site.error;out.stores=site.stores;return out;
}

} }
