// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_caller_abi_facts.hpp"
#include "native/mir/mir.h"
#include "native/object/native_source_result_echo_mir.hpp"
#include "native/object/native_strict_machine.h"
namespace native {
// Selected same-Program ordinary entry/exit observation only. Does not
// certify a general ABI boundary; the exact source-lowered result echo
// is independently checked in this bounded same-Program path.
inline cxc::gpu_compile::NativeProgramEntryRole native_program_entry_role(
        const cxc::gpu_compile::NativeProgramCallerAbiSeal& seal,uint32_t symbol) {
    using namespace cxc::gpu_compile;
    if(!seal.observed()||!seal.provider_machine.observed()||!seal.layout.observed()||
       seal.count!=8)return NativeProgramEntryRole::none;
    if(symbol==seal.caller)return NativeProgramEntryRole::caller;
    NativeProgramEntryRole role=NativeProgramEntryRole::none;
    for(const auto& site:seal.sites)if(site.callee==symbol) {
        const auto current=site.provider?NativeProgramEntryRole::provider:NativeProgramEntryRole::tag;
        if(role!=NativeProgramEntryRole::none&&role!=current)return NativeProgramEntryRole::none;
        role=current;
    }
    if(role==NativeProgramEntryRole::provider) {
        unsigned matches=0;for(const auto& row:seal.provider_machine.rows)matches+=row.symbol==symbol;
        if(matches!=1)return NativeProgramEntryRole::none;
    }
    return role;
}
inline cxc::gpu_compile::NativeProgramEntryAbiRow observe_native_program_entry_abi(
        const lowir::Program& program,const cxc::gpu_compile::NativeProgramCallerAbiSeal& seal,
        uint32_t symbol,const Function& mir) {
    using namespace cxc::gpu_compile;using namespace lowir;
    const auto role=native_program_entry_role(seal,symbol);
    const auto fail=[&](const char* why){
        NativeProgramEntryAbiRow r;r.error=why;r.role=role;r.symbol=symbol;return r;
    };
    if(role==NativeProgramEntryRole::none||symbol>=program.symbols.size()||
       program.target!=target_model::Target::Linux||program.pointer_type()!=Type::pointer(8))
        return fail("entry ABI scope");
    const bool provider=role==NativeProgramEntryRole::provider,caller=role==NativeProgramEntryRole::caller;
    const auto& sym=program.symbols[symbol];
    if(sym.kind!=SymbolKind::FunctionDefinition||sym.detail>=program.functions.size()||
       (sym.metadata.linkage!=ir_model::LLM_DEFAULT&&sym.metadata.linkage!=ir_model::LLM_C)||
       sym.metadata.binding!=(provider||caller?ir_model::SBM_STRONG:ir_model::SBM_WEAK))
        return fail("entry ABI actual definition");
    const auto signature=program.functions[sym.detail].signature;
    if(signature>=program.signatures.size())return fail("entry ABI signature identity");
    const auto& sig=program.signatures[signature];
    const auto type=provider?TypeKind::Void:caller?TypeKind::I32:TypeKind::U8;
    const unsigned n=provider?2:caller?0:1;
    if(sig.parameter_count!=n||sig.first_parameter>program.parameters.size()||
       n>program.parameters.size()-sig.first_parameter||sig.result!=Type::scalar(type)||
       sig.boundary.arity!=ir_model::CAM_FIXED||sig.boundary.returns!=ir_model::CRM_DEFAULT||
       sig.boundary.noalias_result||sig.boundary.this_return||sig.boundary.result_classes||
       !native_program_caller_default_shape(sig.boundary.result_shape))
        return fail("entry ABI actual fixed signature");
    if(!caller) {
        unsigned matches=0;
        for(const auto& site:seal.sites)if(site.callee==symbol) {
            if(site.signature!=signature||site.provider!=provider)return fail("entry ABI source signature identity");
            ++matches;
        }
        if(!matches)return fail("entry ABI source signature unavailable");
    }
    NativeProgramEntryAbiRow out;out.role=role;out.symbol=symbol;out.signature=signature;
    out.linkage=sym.metadata.linkage;out.binding=sym.metadata.binding;out.visibility=sym.metadata.visibility;
    out.unwind=sig.boundary.unwind;out.parameters=n;out.return_type=unsigned(type);
    const auto* params=program.parameters_of(sig);
    if(n&&check_native_program_caller_first_parameter(params[0],program.pointer_type(),provider))
        return fail("entry ABI first parameter");
    if(provider&&(params[1].type!=Type::scalar(TypeKind::I64)||params[1].pass!=ir_model::PPM_DIRECT||
       params[1].alias!=ir_model::PALM_DEFAULT||params[1].object_bytes||params[1].classes||
       !native_program_caller_default_shape(params[1].shape)))return fail("entry ABI second parameter");
    if(mir.symbol!=symbol||!mir.record_abi_calls||mir.word_bytes!=8||mir.variadic||
       mir.params.size()!=n||mir.parts.size()!=n||mir.return_type!=sig.result)
        return fail("entry ABI actual selected entry");
    for(unsigned i=0;i<n;++i) {
        const auto& p=params[i];const auto& a=mir.params[i];const auto& part=mir.parts[i];
        if(a.name!=p.name||a.type!=p.type||a.first_part!=i||a.part_count!=1||
           part.type!=p.type.kind()||part.reg!=(i?RSI:RDI)||part.stack)
            return fail("entry ABI actual incoming register/width");
        out.params[i]={unsigned(part.type),8,unsigned(part.reg),unsigned(p.pass),
            unsigned(p.alias),p.object_bytes,part.stack};
    }
    const bool returns=type!=TypeKind::Void;
    if(mir.return_part_count!=(returns?1u:0u)||
       (returns&&(mir.return_parts[0].reg!=RAX||mir.return_parts[0].type!=type||mir.return_parts[0].stack)))
        return fail("entry ABI actual return parts");
    out.return_parts=mir.return_part_count;out.return_register=returns?RAX:kNoReg;
    if(mir.omit_frame_pointer||mir.preserve_mask||mir.preserve_offset||mir.aligned_base||
       mir.eh_records_pushed||mir.shrink_wrapped||!mir.jump_targets.empty()||!mir.code_labels.empty()||
       mir.stack_size%16||(provider&&mir.stack_size!=16)||(!provider&&!caller&&mir.stack_size))
        return fail("entry ABI actual frame/preserve");
    out.frame_bytes=mir.stack_size;out.preserve_mask=mir.preserve_mask;out.omit_frame_pointer=mir.omit_frame_pointer;
    if(mir.insts.empty()||mir.insts.size()>512||mir.blocks.empty()||mir.blocks.size()>128||
       (!caller&&(mir.blocks.size()!=1||!mir.abi_calls.empty()))||
       (caller&&mir.abi_calls.size()!=8))return fail("entry ABI body/plan extent");
    if(provider)if(const char* error=check_native_source_result_echo_mir(mir))return fail(error);
    unsigned end=0,call_index=0;
    for(const auto& block:mir.blocks) {
        if(block.first!=end||block.first>mir.insts.size()||block.count>mir.insts.size()-block.first)
            return fail("entry ABI actual block coverage");
        end=block.first+block.count;
        for(unsigned j=block.first;j<end;++j) {
            const auto& i=mir.insts[j];
            if(i.nops>3||i.op==Op::TailJump||i.op==Op::IndirectJump||i.op==Op::StackAlloc||
               i.op==Op::StackSave||i.op==Op::StackRestore||i.op==Op::VaStart||i.op==Op::VaArg||
               i.op==Op::Asm||i.op==Op::FRet||
               ((i.op==Op::Sub||i.op==Op::Add)&&i.nops&&i.ops[0].kind==OperandKind::Reg&&i.ops[0].reg==RSP))
                return fail("entry ABI dynamic/extra transfer");
            if(i.op==Op::Call) {
                if(!caller||call_index>=mir.abi_calls.size()||i.nops!=1||i.type!=TypeKind::Void||
                   i.ops[0].kind!=OperandKind::Symbol||i.ops[0].disp||i.ops[0].access!=SymbolAccess::Direct||
                   i.aux2||mir.abi_calls[call_index].stack_bytes||mir.abi_calls[call_index].symbol!=i.ops[0].symbol)
                    return fail("entry ABI outgoing transfer");
                ++call_index;
            }
            if(i.op==Op::Ret) {
                if(i.type!=type||i.nops!=((returns||provider)?1u:0u)||(i.flags&~MF_FRAMELESS)||
                   (provider&&(j+1!=mir.insts.size()||i.ops[0].kind!=OperandKind::Reg||i.ops[0].reg!=RAX))||
                   (returns&&(i.ops[0].kind!=OperandKind::Reg||!is_gpr(i.ops[0].reg)||i.ops[0].reg==RSP)))
                    return fail("entry ABI actual return payload");
                ++out.returns;
            }
        }
    }
    if(end!=mir.insts.size()||call_index!=mir.abi_calls.size()||
       out.returns!=(caller?5u:1u))return fail("entry ABI exit coverage");
    out.direct_calls=call_index;out.mir_instructions=end;out.hidden_result_echo=provider;out.error=nullptr;return out;
}
inline void collect_native_program_entry_abi(cxc::gpu_compile::NativeProgramEntryAbiCollection& entries,
        cxc::gpu_compile::NativeProgramEntryAbiRow row) {
    if(entries.attempts>=entries.rows.size()){entries.error="entry ABI extra definition";return;}
    for(unsigned i=0;i<entries.attempts;++i)if(entries.rows[i].symbol==row.symbol) {
        entries.error="entry ABI duplicate definition";return;
    }
    if(!entries.attempts)entries.error=nullptr;
    entries.rows[entries.attempts++]=row;
}
inline cxc::gpu_compile::NativeProgramEntryAbiObservation reconcile_native_program_entry_abi(
        const cxc::gpu_compile::NativeProgramCallerAbiSeal& seal,
        const cxc::gpu_compile::NativeProgramSelectedAbiObservation& selected,
        const cxc::gpu_compile::NativeProgramPhysicalAbiObservation& physical,
        const std::vector<MachineFunctionRange>& ranges,
        const cxc::gpu_compile::NativeProgramEntryAbiCollection& entries) {
    using namespace cxc::gpu_compile;
    NativeProgramEntryAbiObservation out;out.attempts=entries.attempts;out.rows=entries.rows;
    const auto fail=[&](const char* why){out.error=why;return out;};
    if(entries.error)return fail(entries.error);
    if(!seal.observed()||!selected.observed()||!physical.observed()||!physical.provider_machine.observed()||
       !physical.layout_elf.observed()||!physical.layout_elf.exact_image_retained||entries.attempts!=5||ranges.size()!=5||
       physical.layout_elf.decoded_functions!=5||physical.provider_machine.echoes!=3)return fail("entry ABI placed/decoded prerequisite");
    unsigned providers=0,tags=0,callers=0,params=0,returns=0,calls=0,insts=0,matched=0;
    for(auto& row:out.rows) {
        if(!row.observed())return fail(row.error);
        if(row.role!=native_program_entry_role(seal,row.symbol))return fail("entry ABI actual role");
        const MachineFunctionRange* range=nullptr;
        for(const auto& r:ranges)if(r.lowir_symbol==row.symbol){if(range)return fail("entry ABI range duplicate");range=&r;}
        if(!range)return fail("entry ABI range missing");
        unsigned decoded=0;
        for(const auto& r:physical.layout_elf.decoded_rows)if(r.symbol==row.symbol&&r.placed==range->object_symbol&&r.decoded!=UINT32_MAX) {
            row.decoded_symbol=r.decoded;++decoded;
        }
        if(decoded!=1)return fail("entry ABI decoded identity");
        for(unsigned i=0;i<matched;++i)if(out.rows[i].symbol==row.symbol)return fail("entry ABI duplicate identity");
        row.placed_symbol=range->object_symbol;row.section=range->section;row.offset=range->offset;row.size=range->size;
        ++matched;
        if(row.role==NativeProgramEntryRole::provider) {
            if(!row.hidden_result_echo)return fail("entry ABI source result echo");
            ++providers;
        }
        else if(row.role==NativeProgramEntryRole::tag)++tags;
        else if(row.role==NativeProgramEntryRole::caller) {
            if(row.frame_bytes!=physical.frame_bytes||row.direct_calls!=selected.calls)return fail("entry ABI caller frame/calls");
            ++callers;
        }else return fail("entry ABI role unavailable");
        params+=row.parameters;returns+=row.returns;calls+=row.direct_calls;insts+=row.mir_instructions;
    }
    if(providers!=3||tags!=1||callers!=1||params!=7||returns!=9||calls!=8||matched!=5)
        return fail("entry ABI selected coverage");
    out.definitions=5;out.parameters=params;out.returns=returns;out.direct_calls=calls;out.mir_instructions=insts;
    out.placed_decoded=5;
    // Both selected MIR destination-home identities and independently
    // decoded placed bytes were mandatory; no general ABI admission.
    out.hidden_result_echo_observed=providers;out.error=nullptr;return out;
}
}
