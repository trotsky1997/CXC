// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_caller_abi_facts.hpp"
#include "gpu_compile/native_program_call_effects.hpp"
#include "gpu_compile/native_program_caller_control.hpp"
namespace cxc { namespace gpu_compile {
inline NativeProgramProviderMachineSeal seal_native_program_provider_machine(
        const std::array<NativeProgramProviderClosure,3>& closures,
        const NativeProgramReturnHandoff& handoff,const NativeProgramCallerAbiSeal& abi) {
    using namespace lowir;
    const auto fail=[](const char* why){NativeProgramProviderMachineSeal r;r.error=why;return r;};
    if(!handoff.observed()||handoff.provider_closures!=3||handoff.provider_destructors!=11||
       handoff.owners!=4||!abi.observed()||!abi.control.observed())return fail("provider closure prerequisite");
    NativeProgramProviderMachineSeal out;
    for(const auto& p:closures) {
        const auto& site=p.site;const auto& w=p.writes;
        if(!p.lifetime_observed||!w.observed()||!site.lifetime.observed||!site.lifetime.source_identity||
           site.symbol==kNoId||site.symbol==abi.caller||w.symbol!=site.symbol||
           site.lifetime.symbol!=site.symbol||site.lifetime.returned!=w.returned||
           w.returned==kNoId||site.enum_bits>255||(!site.error&&site.enum_bits)||
           w.error_alternative!=site.error||site.count!=(site.error?3u:2u)||w.regions!=site.count||
           site.lifetime.destructor_checks!=(site.error?4u:3u))return fail("provider source identity");
        for(unsigned j=0;j<out.providers;++j)if(out.rows[j].symbol==site.symbol)return fail("provider duplicate");
        for(unsigned j=0;j<site.count;++j) {
            const auto& a=site.stores[j];const auto& b=w.stores[j];
            if(a.instruction==kNoId||a.instruction!=b.instruction||a.offset!=b.offset||
               a.width!=b.width||a.depth!=b.depth)return fail("provider store identity");
        }
        const auto last=w.stores[w.regions-1].instruction;
        unsigned owners=0;
        for(const auto& h:handoff.handoffs)if(h.provider==site.symbol) {
            if(h.returned!=w.returned||h.last_store!=last||h.regions!=site.count)return fail("provider handoff identity");
            unsigned matched=0;
            for(const auto& a:abi.sites)
                if(a.provider&&a.callee==site.symbol&&a.call==h.call&&a.slot==h.slot)++matched;
            if(matched!=1)return fail("provider actual call identity");
            ++owners;
        }
        if(owners!=(site.error?1u:2u))return fail("provider call multiplicity");
        out.rows[out.providers++]={site.symbol,w.returned,last,site.error,site.enum_bits,site.count,site.lifetime.destructor_checks};
        out.stores+=site.count;out.destructors+=site.lifetime.destructor_checks;
    }
    if(out.providers!=3||out.stores!=8||out.destructors!=11)return fail("provider closure coverage");
    out.error=nullptr;return out;
}
inline NativeProgramCallerAbiSeal seal_native_program_caller_abi(const lowir::Program& p,
        const NativeProgramNormalRegions& normal,const NativeProgramCallEffectReconciliation& effects,
        const LowirFacts& facts) {
    using namespace lowir;
    const auto fail=[](const char* why){NativeProgramCallerAbiSeal r;r.error=why;return r;};
    if(!normal.observed()||!effects.observed()||effects.calls!=8||normal.owner_count!=4||
       p.target!=target_model::Target::Linux||p.pointer_type()!=Type::pointer(8))return fail("prerequisite");
    const auto definition=[&](SymbolId symbol)->const Function* {
        if(symbol>=p.symbols.size())return nullptr;
        const auto& s=p.symbols[symbol];
        return s.kind==SymbolKind::FunctionDefinition&&s.detail<p.functions.size()&&p.functions[s.detail].body?
            &p.functions[s.detail]:nullptr;
    };
    const auto* own=definition(normal.caller);
    if(!own||own->signature>=p.signatures.size())return fail("caller definition");
    const auto& b=*own->body;const auto& own_sig=p.signatures[own->signature];
    if(own_sig.parameter_count||own_sig.result!=Type::scalar(TypeKind::I32)||b.parameter_count||b.slots.size()!=4||
       facts.direct_call_constants.arguments.size()!=12||!facts.direct_call_constants.issues.empty())
        return fail("caller signature/arguments");
    NativeProgramCallerAbiSeal out;out.caller=normal.caller;
    for(const auto& row:effects.rows) {
        const auto* f=definition(row.callee);
        if(!f||f->signature>=p.signatures.size()||row.slot>=4||row.call>=b.instructions.size())
            return fail("callee definition");
        const auto& owner=normal.owners[row.slot];const auto& inst=b.instructions[row.call];
        if(owner.slot!=row.slot||row.callee!=(row.provider?owner.provider:owner.tag_accessor)||
           row.call!=(row.provider?owner.provider_call:owner.tag_call)||inst.op!=Opcode::Call||inst.sub||
           !(inst.ops[0]==Value::symbol(row.callee))||inst.extra_count!=(row.provider?2u:1u)||
           inst.extra_first>=b.operands.size()||inst.extra_count>b.operands.size()-inst.extra_first||
           ((inst.flags&IF_SIGNATURE)&&(inst.immediate<0||uint64_t(inst.immediate)>=p.signatures.size())))
            return fail("call identity");
        for(unsigned j=0;j<out.count;++j)if(out.sites[j].call==row.call)return fail("duplicate call");
        const auto& sig=p.signatures[f->signature];
        if(p.call_boundary(inst)!=&sig||sig.parameter_count!=inst.extra_count||
           sig.first_parameter>=p.parameters.size()||sig.parameter_count>p.parameters.size()-sig.first_parameter||
           sig.boundary.arity!=ir_model::CAM_FIXED||sig.boundary.returns!=ir_model::CRM_DEFAULT||
           sig.boundary.noalias_result||sig.boundary.this_return||sig.boundary.result_classes||
           !native_program_caller_default_shape(sig.boundary.result_shape)||
           sig.result!=Type::scalar(row.provider?TypeKind::Void:TypeKind::U8)||inst.type!=sig.result)
            return fail("actual call signature");
        const auto* args=p.parameters_of(sig);
        const auto actual_first=observe_native_program_caller_first_parameter(args[0]);
        if(const auto* why=check_native_program_caller_first_parameter(args[0],p.pointer_type(),row.provider)) {
            auto refused=fail(why);
            refused.failed_first_parameter={row.slot,row.callee,row.call,f->signature,
                kNoId,inst.result,row.provider,0,actual_first};
            return refused;
        }
        const auto address=b.operands[inst.extra_first];
        if(!address.is(ValueKind::Temp)||address.index>=b.temps.size()||b.temps[address.index].type!=p.pointer_type()||
           b.temps[address.index].def>=b.instructions.size())return fail("actual argument root");
        const auto& addr=b.instructions[b.temps[address.index].def];
        if(addr.op!=Opcode::Addr||!(addr.ops[0]==Value::slot(row.slot))||addr.result!=address.index||
           b.slots[row.slot].kind!=SlotKind::Plain||b.slots[row.slot].type!=Type::object(24,3))
            return fail("actual argument root");
        NativeProgramCallerAbiSite site{row.slot,row.callee,row.call,f->signature,address.index,inst.result,row.provider,0,actual_first};
        if(row.provider) {
            if(args[1].type!=Type::scalar(TypeKind::I64)||args[1].pass!=ir_model::PPM_DIRECT||
               args[1].alias!=ir_model::PALM_DEFAULT||args[1].object_bytes||args[1].classes||
               !native_program_caller_default_shape(args[1].shape)||inst.result!=kNoId)return fail("actual provider value parameter");
            const auto value=b.operands[inst.extra_first+1];
            if(!value.is(ValueKind::Integer)||value.index>=b.literals.size())return fail("actual provider literal");
            site.value=b.literals[value.index].low;
            unsigned matches=0;
            for(const auto& x:facts.direct_call_constants.arguments)
                if(x.caller==normal.caller&&x.callee==row.callee&&x.instruction==row.call&&x.ordinal==1) {
                    if(x.target_kind!=LowirCallTargetKind::defined_function||!(x.argument==value)||
                       x.fact.state!=ConstState::known||!x.fact.value||*x.fact.value!=site.value)return fail("actual constant value");
                    ++matches;
                }
            if(matches!=1)return fail("actual constant value");
        }else if(inst.result>=b.temps.size()||b.temps[inst.result].type!=Type::scalar(TypeKind::U8)||
                 b.temps[inst.result].def!=row.call)return fail("actual tag result");
        for(const auto& read:normal.reads)if(read.slot==site.slot) {
            if(site.read_count>=site.reads.size())return fail("actual caller read footprint");
            site.reads[site.read_count++]={read.offset,read.width};
        }
        if(site.read_count!=(owner.tag_bit?1u:2u))return fail("actual caller read footprint");
        out.sites[out.count++]=site;
    }
    if(out.count!=8)return fail("call coverage");
    out.error=nullptr;
    for(const auto& f:facts.functions)if(f.symbol==out.caller) {
        out.control=seal_native_program_caller_control(b,normal,out,f);break;
    }
    return out;
}
} }
