// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_source_bridge.hpp"
#include "gpu_compile/stages.hpp"
#include "native/target.h"
#include "native/object/native_program_caller_abi.hpp"
#include "native/object/native_program_entry_abi.hpp"
namespace native {
// This ephemeral gate is for private candidate selection only. No artifact,
// receipt, numeric symbol name or externally supplied flag is authority.
class NativeProgramCandidateMachineGate;
class NativeProgramCandidateAbiBoundary {
    friend class NativeProgramCandidateMachineGate;
    const lowir::Program* program_=nullptr;
    const Function* mir_=nullptr;
    const cxc::gpu_compile::NativeProgramCallerAbiSeal* seal_=nullptr;
    std::array<lowir::SymbolId,3> providers_{lowir::kNoId,lowir::kNoId,lowir::kNoId};
    lowir::SymbolId tag_=lowir::kNoId;
    cxc::gpu_compile::NativeProgramEntryAbiRow entry_;
    cxc::gpu_compile::NativeProgramSelectedAbiObservation calls_;
    const char* error_="no-candidate-abi-boundary";
public:
    bool observed()const{return error_==nullptr;}
    const char* error()const{return error_;}
    const auto& entry()const{return entry_;}
    const auto& calls()const{return calls_;}
    // One exact first-parameter recognition for an already observed
    // selected caller or tag. Generic ABI checks are still mandatory,
    // including signature, entry, every plan/call, flags, work, stack
    // and returns. This never admits any other parameter.
    bool first_parameter(const lowir::Program& program,const Function& mir,
            lowir::SymbolId own,lowir::SymbolId target,lowir::SignatureId signature,
            unsigned index,const lowir::Parameter& parameter)const {
        using namespace cxc::gpu_compile;using namespace lowir;
        if(!observed()||program_!=&program||mir_!=&mir||!seal_||
           own!=entry_.symbol||mir.symbol!=own||index||
           target>=program.symbols.size()||signature>=program.signatures.size())
            return false;
        const auto& s=program.symbols[target];
        if(s.kind!=SymbolKind::FunctionDefinition||s.detail>=program.functions.size()||
           program.functions[s.detail].signature!=signature)return false;
        const auto& sig=program.signatures[signature];
        if(!sig.parameter_count||sig.first_parameter>=program.parameters.size()||
           &parameter!=&program.parameters[sig.first_parameter])return false;
        bool provider=false;
        if(entry_.role==NativeProgramEntryRole::caller) {
            if(!calls_.observed())return false;
            for(auto p:providers_)if(p==target)provider=true;
            if(!provider&&target!=tag_)return false;
            unsigned matched=0;
            for(const auto& row:calls_.rows)if(row.site.callee==target) {
                if(row.site.signature!=signature||row.site.provider!=provider)return false;
                ++matched;
            }
            if(!matched)return false;
        }else if(entry_.role!=NativeProgramEntryRole::tag||own!=tag_||
                  target!=own||signature!=entry_.signature)return false;
        return !check_native_program_caller_first_parameter(parameter,program.pointer_type(),provider);
    }
};
class NativeProgramCandidateMachineGate {
    const lowir::Program* program_=nullptr;
    const cxc::gpu_compile::NativeProgramCallerAbiSeal* seal_=nullptr;
    std::array<lowir::SymbolId,3> providers_{lowir::kNoId,lowir::kNoId,lowir::kNoId};
    lowir::SymbolId caller_=lowir::kNoId,tag_=lowir::kNoId;
    const char* error_="no-candidate-machine-gate";
public:
    static constexpr bool final_admission=false;
    bool observed()const{return error_==nullptr;}
    const char* error()const{return error_;}
    static NativeProgramCandidateMachineGate bind(const lowir::Program& p,
            const cxc::gpu_compile::NativeProgramSourceBridge& bridge,
            const cxc::gpu_compile::NativeProgramCallerAbiSeal& seal,
            Target target,cxc::gpu_compile::Device device,EhModel eh,int optimization,
            bool strict_machine,bool no_language_eh,bool streaming,bool assembly) {
        using namespace cxc::gpu_compile;using namespace lowir;
        NativeProgramCandidateMachineGate out;
        const auto fail=[&](const char* e){out.error_=e;return out;};
        if(target!=Target::Linux||p.target!=target||p.pointer_type()!=Type::pointer(8)||
           device!=Device::cpu||eh!=EhModel::Course||optimization||!strict_machine||
           !no_language_eh||streaming||assembly)
            return fail("candidate-machine-profile");
        if(const char* error=native_program_source_bridge_preopt(p,bridge,seal))return fail(error);
        if(!p.jump_thunks.empty()||!p.equivalent_entries.empty())return fail("candidate-machine-alternate-entry");
        unsigned functions=0;
        for(SymbolId id=0;id<p.symbols.size();++id) {
            const auto& s=p.symbols[id];if(s.kind!=SymbolKind::FunctionDefinition)continue;
            if(s.detail>=p.functions.size()||!p.functions[s.detail].body)return fail("candidate-machine-definition");
            const auto r=native_program_entry_role(seal,id);
            if(id==bridge.caller) {if(r!=NativeProgramEntryRole::caller)return fail("candidate-machine-caller");}
            else if(id==bridge.tag) {if(r!=NativeProgramEntryRole::tag)return fail("candidate-machine-tag");}
            else {
                unsigned n=0;for(auto provider:bridge.providers)if(provider==id)++n;
                if(n!=1||r!=NativeProgramEntryRole::provider)return fail("candidate-machine-provider");
            }
            ++functions;
        }
        if(functions!=5)return fail("candidate-machine-definition-coverage");
        out.program_=&p;out.seal_=&seal;out.providers_=bridge.providers;
        out.caller_=bridge.caller;out.tag_=bridge.tag;out.error_=nullptr;return out;
    }
    cxc::gpu_compile::NativeProgramEntryRole role(const lowir::Program& p,
            const cxc::gpu_compile::NativeProgramCallerAbiSeal& seal,lowir::SymbolId symbol)const {
        using namespace cxc::gpu_compile;using namespace lowir;
        if(!observed()||program_!=&p||seal_!=&seal||symbol>=p.symbols.size())
            return NativeProgramEntryRole::none;
        const auto& s=p.symbols[symbol];
        if(s.kind!=SymbolKind::FunctionDefinition||s.detail>=p.functions.size()||!p.functions[s.detail].body)
            return NativeProgramEntryRole::none;
        const auto r=native_program_entry_role(seal,symbol);
        if(symbol==caller_&&r==NativeProgramEntryRole::caller)return r;
        if(symbol==tag_&&r==NativeProgramEntryRole::tag)return r;
        if(r==NativeProgramEntryRole::provider)for(auto id:providers_)if(symbol==id)return r;
        return NativeProgramEntryRole::none;
    }
    // Call on actual selector output before generic ValidateNativeStrictAbi.
    // The return value borrows only this live immutable Program, seal and
    // exact MIR until that generic check returns. Do not persist or reuse it.
    NativeProgramCandidateAbiBoundary observe(const lowir::Program& p,
            const cxc::gpu_compile::NativeProgramCallerAbiSeal& seal,lowir::SymbolId symbol,
            const Function& mir)const {
        using namespace cxc::gpu_compile;
        NativeProgramCandidateAbiBoundary out;
        const auto fail=[&](const char* e){out.error_=e;return out;};
        const auto r=role(p,seal,symbol);
        if(r==NativeProgramEntryRole::none)return fail("candidate-machine-role-identity");
        out.entry_=observe_native_program_entry_abi(p,seal,symbol,mir);
        if(!out.entry_.observed())return fail(out.entry_.error);
        if(r==NativeProgramEntryRole::caller) {
            out.calls_=observe_native_program_caller_abi(seal,mir);
            if(!out.calls_.observed())return fail(out.calls_.error);
        }
        out.program_=&p;out.mir_=&mir;out.seal_=&seal;out.providers_=providers_;out.tag_=tag_;
        out.error_=nullptr;return out;
    }
};
} // namespace native
