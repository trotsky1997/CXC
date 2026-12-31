// SPDX-License-Identifier: Apache-2.0
#include "native_strict_allocation_lifetime.hpp"
#include "lowir_cfg.hpp"
#include "lowir_use_def.hpp"
#include <array>

namespace cxc::gpu_compile {
namespace {
using namespace lowir;
bool literal(const FunctionBody& b,Value v,std::uint64_t n) {
    return v.is(ValueKind::Integer)&&v.index<b.literals.size()&&
        b.literals[v.index].high==0&&b.literals[v.index].low==n;
}
bool empty(Value v){return v.is(ValueKind::None);}
bool placed_result(const FunctionBody& b,const Instruction& i,InstId id,Type t) {
    return i.result<b.temps.size()&&b.temps[i.result].def==id&&b.temps[i.result].type==t;
}
bool plain(const Instruction& i,Opcode op,Type t) {
    return i.op==op&&i.type==t&&!i.flags&&!i.sub&&!i.extra_count;
}
// Actual selected lexical pointer loads/stores have exactly IF_TYPED.
// No volatile, atomic, untyped, alternate address or lifetime admission.
bool typed_slot_access(const Instruction& i,Opcode op,Type t) {
    return i.op==op&&i.type==t&&i.flags==IF_TYPED&&!i.sub&&!i.extra_count;
}
bool call(const FunctionBody& b,const Instruction& i,SymbolId target,Type t) {
    return i.op==Opcode::Call&&i.type==t&&!i.sub&&!(i.flags&~IF_SIGNATURE)&&
        i.ops[0]==Value::symbol(target)&&empty(i.ops[1])&&empty(i.ops[2])&&
        i.extra_count==1&&i.extra_first<b.operands.size();
}
bool normal_return(const FunctionBody& b,const Instruction& i,std::uint64_t value) {
    return plain(i,Opcode::Return,Type::scalar(TypeKind::I32))&&i.result==kNoId&&
        literal(b,i.ops[0],value)&&empty(i.ops[1])&&empty(i.ops[2]);
}
bool boundary(const Program& p,const Signature* s,Type result,Type arg) {
    return s && s->parameter_count==1 && s->first_parameter<p.parameters.size() &&
        s->result==result && p.parameters_of(*s)[0].type==arg &&
        p.parameters_of(*s)[0].pass==ir_model::PPM_DIRECT &&
        s->boundary.arity==ir_model::CAM_FIXED&&s->boundary.unwind==ir_model::CUM_NO;
}
const Signature* definition_boundary(const Program& p,SymbolId id,SymbolKind kind) {
    if(id>=p.symbols.size())return nullptr;
    const auto& s=p.symbols[id];
    if(s.kind!=kind||s.detail>=p.functions.size())return nullptr;
    const auto& f=p.functions[s.detail];
    if(f.signature>=p.signatures.size())return nullptr;
    return &p.signatures[f.signature];
}
}

NativeAllocationLifetimeLowir check_native_allocation_lifetime_body(
    const lowir::FunctionBody& b,lowir::SymbolId alloc,lowir::SymbolId free,lowir::SlotId cell)
{
    using namespace lowir;
    NativeAllocationLifetimeLowir r;
    auto fail=[&](const char* why){r.unsupported=why;return r;};
    const Type ptr=Type::pointer(8),i32=Type::scalar(TypeKind::I32),i64=Type::scalar(TypeKind::I64),v=Type::scalar(TypeKind::Void);
    // Exact observed bounded source shape, not a merely populated CFG:
    // six entry instructions; null returns, non-null jump to free block.
    if(alloc==kNoId||free==kNoId||alloc==free||b.pointer_bytes!=8||b.parameter_count||
       b.blocks.size()!=4||b.layout.size()!=4||b.instructions.size()!=11||
       b.temps.size()!=5||b.slots.size()!=1||cell!=0||b.slots[cell].kind!=SlotKind::Plain||
       b.slots[cell].type!=ptr||!b.code_labels.empty()||b.operands.size()!=2||b.literals.size()>32)
        return fail("allocation lifetime outside exact one-cell, two-path bounded LowIR scope");
    const auto cfg=lower_cfg(b);
    if(!cfg || cfg.value.block_ids.size()!=4 || cfg.value.predecessors.size()!=3)
        return fail("allocation lifetime has incomplete actual CFG");
    std::array<bool,11> seen{};
    auto placed=[&](BlockId block,std::size_t count,std::array<InstId,6>& ids) {
        if(block>=b.blocks.size())return false;
        auto id=b.blocks[block].first;
        for(std::size_t n=0;n<count;++n) {
            if(id>=b.instructions.size()||seen[id])return false;
            seen[id]=true;ids[n]=id;++r.work;
            if(n+1==count)return id==b.blocks[block].last&&b.instructions[id].next==kNoId;
            if(id==b.blocks[block].last)return false;
            id=b.instructions[id].next;
        }
        return false;
    };
    std::array<InstId,6> e{},n{},j{},s{};
    const BlockId entry=b.layout[0];
    if(!placed(entry,6,e))return fail("allocation entry must be exact create/store/load/null/compare/branch");
    const auto& a=b.instructions[e[0]];
    const auto& st=b.instructions[e[1]];
    const auto& ld=b.instructions[e[2]];
    const auto& z=b.instructions[e[3]];
    const auto& cmp=b.instructions[e[4]];
    const auto& br=b.instructions[e[5]];
    if(!call(b,a,alloc,ptr)||!placed_result(b,a,e[0],ptr))
        return fail("allocation call lacks exact selected pointer result");
    const auto extent=b.operands[a.extra_first];
    if(!extent.is(ValueKind::Integer)||extent.index>=b.literals.size()||
       b.literals[extent.index].high||!b.literals[extent.index].low||b.literals[extent.index].low>64)
        return fail("allocation extent not a checked positive literal <=64");
    if(!typed_slot_access(st,Opcode::Store,ptr)||st.result!=kNoId||st.ops[0]!=Value::temp(a.result)||
       st.ops[1]!=Value::slot(cell)||!empty(st.ops[2])||
       !typed_slot_access(ld,Opcode::Load,ptr)||!placed_result(b,ld,e[2],ptr)||ld.ops[0]!=Value::slot(cell)||
       !empty(ld.ops[1])||!empty(ld.ops[2]))
        return fail("allocation result must use the one exact private spill cell");
    // Actual nullptr conversion is an unflagged pointer Copy of literal zero.
    if(!plain(z,Opcode::Copy,ptr)||!placed_result(b,z,e[3],ptr)||
       !literal(b,z.ops[0],0)||!empty(z.ops[1])||!empty(z.ops[2])||
       cmp.op!=Opcode::Compare||cmp.type!=ptr||cmp.sub!=static_cast<std::uint8_t>(ComparePredicate::Eq)||
       cmp.flags||cmp.extra_count||!placed_result(b,cmp,e[4],i64)||
       cmp.ops[0]!=Value::temp(ld.result)||cmp.ops[1]!=Value::temp(z.result)||!empty(cmp.ops[2])||
       !plain(br,Opcode::Branch,v)||br.result!=kNoId||br.ops[0]!=Value::temp(cmp.result)||
       !br.ops[1].is(ValueKind::Block)||!br.ops[2].is(ValueKind::Block)||br.ops[1]==br.ops[2])
        return fail("allocation null branch not tied to actual loaded pointer and typed null constant");
    const auto null_block=br.ops[1].index,live_jump=br.ops[2].index;
    if(!placed(null_block,1,n)||!normal_return(b,b.instructions[n[0]],0)||
       !placed(live_jump,1,j))
        return fail("null path must return without release; successful path must continue");
    const auto& jump=b.instructions[j[0]];
    if(!plain(jump,Opcode::Jump,v)||jump.result!=kNoId||!jump.ops[0].is(ValueKind::Block)||
       !empty(jump.ops[1])||!empty(jump.ops[2])||!placed(jump.ops[0].index,3,s))
        return fail("successful allocation must enter the exact release block");
    const auto& again=b.instructions[s[0]];
    const auto& release=b.instructions[s[1]];
    if(!typed_slot_access(again,Opcode::Load,ptr)||!placed_result(b,again,s[0],ptr)||
       again.ops[0]!=Value::slot(cell)||!empty(again.ops[1])||!empty(again.ops[2])||
       !call(b,release,free,v)||release.result!=kNoId||
       b.operands[release.extra_first]!=Value::temp(again.result)||
       !normal_return(b,b.instructions[s[2]],1))
        return fail("live pointer must be loaded from the same cell and released once before return");
    for(bool used:seen)if(!used)return fail("uncovered allocation instruction");
    // Existing use-def adapter independently accounts for every actual
    // pointer/condition use; no cast, forwarding, additional load or use.
    const auto ud=lower_use_def(b);
    if(!ud||ud.value.instruction_ids.size()!=11||ud.value.input.operands.size()!=5)
        return fail("allocation body has unmatched actual use-def coverage");
    const std::array<TempId,5> expected={a.result,ld.result,z.result,cmp.result,again.result};
    for(std::size_t i=0;i<expected.size();++i)
        if(ud.value.input.operands[i]!=expected[i])
            return fail("allocation body pointer/branch use-def identities differ");
    r.allocate=e[0];r.release=s[1];r.branch=e[5];r.result=a.result;
    r.extent=b.literals[extent.index].low;r.cells=1;r.stores=1;r.loads=2;
    r.uses=5;r.branches=1;r.exit_paths=2;r.work+=cfg.value.predecessors.size()+r.uses;
    return r;
}

NativeAllocationLifetimeLowir check_native_allocation_lifetime_lowir(
    const lowir::Program& p,const NativeAllocationLifetimeIdentity& id)
{
    using namespace lowir;
    NativeAllocationLifetimeLowir r;
    auto fail=[&](const char* why){r.unsupported=why;return r;};
    const auto ptr=Type::pointer(8),i64=Type::scalar(TypeKind::I64),v=Type::scalar(TypeKind::Void);
    const auto* f=definition_boundary(p,id.function,SymbolKind::FunctionDefinition);
    const auto* a=definition_boundary(p,id.allocate,SymbolKind::FunctionDeclaration);
    const auto* d=definition_boundary(p,id.release,SymbolKind::FunctionDeclaration);
    if(p.target!=target_model::Target::Linux||!f||f->parameter_count||
       f->result!=Type::scalar(TypeKind::I32)||f->boundary.arity!=ir_model::CAM_FIXED||
       !boundary(p,a,ptr,i64)||!boundary(p,d,v,ptr))
        return fail("allocation lifetime lacks exact distinct selected ABI boundaries");
    const auto& b=p.functions[p.symbols[id.function].detail].body;
    if(!b)return fail("allocation lifetime missing actual definition");
    r=check_native_allocation_lifetime_body(*b,id.allocate,id.release,id.private_cell);
    if(!r.covered())return r;
    if(!boundary(p,p.call_boundary(b->instructions[r.allocate]),ptr,i64)||
       !boundary(p,p.call_boundary(b->instructions[r.release]),v,ptr))
        return fail("allocation lifetime has inconsistent actual call boundaries");
    return r;
}

}
