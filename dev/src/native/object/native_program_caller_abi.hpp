// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_caller_abi_facts.hpp"
#include "native/mir/mir.h"
namespace native {
// Read actual final selected MIR and actual selector-recorded LowIR call
// identities. No ABI reclassification or generic Strict permission.
inline cxc::gpu_compile::NativeProgramSelectedAbiObservation observe_native_program_caller_abi(
        const cxc::gpu_compile::NativeProgramCallerAbiSeal& seal,const Function& mir) {
    using namespace cxc::gpu_compile;
    using lowir::TypeKind;
    const auto fail=[](const char* why){NativeProgramSelectedAbiObservation r;r.error=why;return r;};
    if(!seal.observed()||seal.count!=8||seal.caller==lowir::kNoId||mir.symbol!=seal.caller||
       !mir.record_abi_calls||mir.word_bytes!=8||mir.variadic||!mir.params.empty()||!mir.parts.empty()||
       mir.return_type!=lowir::Type::scalar(TypeKind::I32)||mir.return_part_count!=1||
       mir.return_parts[0].reg!=RAX||mir.return_parts[0].type!=TypeKind::I32||mir.return_parts[0].stack||
       mir.abi_calls.size()!=8)return fail("selected caller entry/plan count");
    NativeProgramSelectedAbiObservation out;out.caller=seal.caller;
    unsigned matched=0,plan_index=0;uint64_t prior_end=0;
    for(const auto& block:mir.blocks) {
        if(block.first<prior_end||block.first>mir.insts.size()||
           block.count>mir.insts.size()-block.first)return fail("selected MIR block bounds");
        prior_end=uint64_t(block.first)+block.count;
        for(unsigned j=0;j<block.count;++j) {
            const auto index=block.first+j;const auto& inst=mir.insts[index];
            if(inst.op==Op::TailJump||inst.op==Op::IndirectJump||inst.op==Op::StackAlloc||
               inst.op==Op::StackSave||inst.op==Op::StackRestore||inst.op==Op::Asm)
                return fail("selected transfer outside scoped ABI");
            if(inst.op!=Op::Call)continue;
            if(plan_index>=mir.abi_calls.size()||inst.nops!=1||inst.type!=TypeKind::Void||
               inst.ops[0].kind!=OperandKind::Symbol||inst.ops[0].disp||inst.ops[0].access!=SymbolAccess::Direct)
                return fail("selected direct call");
            const auto& plan=mir.abi_calls[plan_index++];
            unsigned match=seal.sites.size();
            for(unsigned k=0;k<seal.sites.size();++k)if(seal.sites[k].call==plan.lowir_instruction) {
                if(match!=seal.sites.size())return fail("duplicate sealed call");match=k;
            }
            if(match==seal.sites.size()||(matched&(1u<<match)))return fail("selected call identity");
            matched|=1u<<match;const auto& site=seal.sites[match];
            const auto mask=reg_bit(RDI)|(site.provider?reg_bit(RSI):0);
            const auto type=site.provider?TypeKind::Void:TypeKind::U8;
            const auto reg=site.provider?kNoReg:RAX;const unsigned parts=site.provider?0:1;
            if(plan.symbol!=site.callee||inst.ops[0].symbol!=site.callee||plan.argument_mask!=mask||
               inst.aux!=mask||plan.stack_bytes||inst.aux2||narrow_arguments(inst)||
               plan.return_type!=type||plan.return_register!=reg||plan.return_part_count!=parts)
                return fail("selected actual argument/return ABI");
            out.rows[out.calls++]={site,index,plan.argument_mask,plan.stack_bytes,unsigned(plan.return_type),
                unsigned(plan.return_register),plan.return_part_count};
            if(site.provider)++out.provider_calls;else ++out.tag_calls;
            out.register_arguments+=site.provider?2:1;out.stack_bytes+=plan.stack_bytes;
        }
    }
    if(prior_end!=mir.insts.size()||matched!=255||plan_index!=8||out.calls!=8||
       out.provider_calls!=4||out.tag_calls!=4||out.register_arguments!=12||out.stack_bytes)
        return fail("selected call coverage");
    out.error=nullptr;return out;
}
}
