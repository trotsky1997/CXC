// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_facts.hpp"
#include "gpu_compile/native_program_caller_abi_facts.hpp"
#include "lower/program_lowering.h"
#include "sema/native_expected_layout_observer.h"
#include "sema/native_expected_projection_plan.h"
#include <array>

namespace cxc::gpu_compile {
// Source-to-LowIR candidate identity only. It is not source admission,
// ABI/ownership proof, or final Strict permission. A Program pointer is
// transient, only while both actual units share that live Program.
enum class NativeProgramSourceRole { none,provider,caller };
struct NativeProgramBoundDefinition {
    lowir::SymbolId symbol=lowir::kNoId;
    uint32_t function=lowir::kNoId;
};
struct NativeProgramBoundOwner {
    lowir::SlotId slot=lowir::kNoId;
    lowir::SymbolId provider=lowir::kNoId;
    unsigned ordinal=UINT32_MAX;
};
struct NativeProgramSourceUnitCapture {
    const char* error="no-source-unit";
    const lowir::Program* program=nullptr;
    NativeProgramSourceRole role=NativeProgramSourceRole::none;
    unsigned unit=UINT32_MAX,definitions=0;
    std::string source;
    std::array<NativeProgramBoundDefinition,3> functions{};
    lowir::SymbolId layout=lowir::kNoId,caller=lowir::kNoId,tag=lowir::kNoId;
    std::array<NativeProgramBoundOwner,4> owners{};
    std::array<NativeProgramReadSite,6> reads{};
    bool observed()const{return error==nullptr;}
};

inline const lowir::Function* native_program_bound_definition(
        const lowir::Program& p,const NativeProgramBoundDefinition& d) {
    if(d.symbol>=p.symbols.size()||d.function>=p.functions.size())return nullptr;
    const auto& s=p.symbols[d.symbol];
    return s.kind==lowir::SymbolKind::FunctionDefinition&&s.detail==d.function&&p.functions[d.function].body?
        &p.functions[d.function]:nullptr;
}
inline bool native_program_same_read(const NativeProgramReadSite& a,const NativeProgramReadSite& b) {
    return a.caller==b.caller&&a.callee==b.callee&&a.destination==b.destination&&
        a.boolean_getter==b.boolean_getter&&a.guard_bit==b.guard_bit&&
        a.field.instruction==b.field.instruction&&a.field.offset==b.field.offset&&
        a.field.width==b.field.width&&a.field.depth==b.field.depth;
}
// Call only immediately after actual lower_unit of the selected source
// plan, before another graph replaces the lowering entity maps. The
// typed source checker is independent and must authorize that use of
// the plan; this function cannot grant it. No semantic pointer is kept.
inline NativeProgramSourceUnitCapture capture_native_program_source_unit(
        lower::ProgramLowering& lowering,const NativeProgramUnitSites& sites,
        const std::vector<lower::ProgramLowering::DefinitionIdentity>& definitions,unsigned unit,
        const sema::NativeExpectedProviderPlan* provider,const sema::NativeExpectedProjectionPlan* caller,
        const sema::NativeExpectedLayoutSource* layout=nullptr) {
    using namespace lowir;
    NativeProgramSourceUnitCapture out;
    const auto fail=[&](const char* why){out.error=why;return out;};
    const auto& p=lowering.program();
    if(bool(provider)==bool(caller)||unit!=(provider?0u:1u)||sites.source.empty()||
       sites.source.size()>4096||!lowering.object_mode()||lowering.host_objects()||
       lowering.exceptions()||lowering.streaming()||p.target!=target_model::Target::Linux||
       p.pointer_type()!=Type::pointer(8))return fail("source-candidate-profile");
    out.program=&p;out.unit=unit;out.source=sites.source;
    out.role=provider?NativeProgramSourceRole::provider:NativeProgramSourceRole::caller;
    if(definitions.size()!=(provider?3u:2u))return fail("source-material-definition-coverage");
    const auto bind=[&](const sema::FunctionEntity* f) {
        NativeProgramBoundDefinition result;
        unsigned n=0;
        for(const auto& d:definitions)if(d.entity==f) {
            if(!f||++n!=1||d.abi_object_name.empty()||
               lowering.existing_function_symbol(f)!=d.symbol)return NativeProgramBoundDefinition{};
            result={d.symbol,d.function_index};
            if(!native_program_bound_definition(p,result))return NativeProgramBoundDefinition{};
            const auto& s=p.symbols[d.symbol];
            const auto name=s.metadata.object?s.metadata.object:s.name;
            if(!name||name>=p.names.size()||d.abi_object_name!=p.spelling(name))
                return NativeProgramBoundDefinition{};
        }
        return result;
    };
    if(provider) {
        if(!layout||!layout->observed()||!layout->variable||!sites.provider_layout.observed()||
           sites.provider_layout.symbol!=lowering.existing_variable_symbol(layout->variable)||
           sites.provider_layout.values!=layout->values||sites.provider_layout.queries!=6||
           sites.providers.size()!=3||!sites.reads.empty()||!sites.lexical_locals.empty())
            return fail("source-provider-layout-identity");
        out.layout=sites.provider_layout.symbol;
        if(out.layout>=p.symbols.size()||p.symbols[out.layout].kind!=SymbolKind::GlobalDefinition)
            return fail("source-provider-layout-definition");
        for(const auto& r:provider->returns) {
            const auto d=bind(r.function);
            if(!native_program_bound_definition(p,d)||d.symbol==out.layout)return fail("source-provider-definition");
            unsigned n=0;
            for(const auto& site:sites.providers)if(site.symbol==d.symbol) {
                if(++n!=1||!site.lifetime.source_identity||site.lifetime.symbol!=site.symbol||
                   site.error!=bool(r.enumerator)||site.count!=(r.enumerator?3u:2u)||
                   (r.enumerator&&(!r.enumerator->facts||site.enum_bits!=r.enumerator->facts->value)))
                    return fail("source-provider-consumed-site");
            }
            if(n!=1)return fail("source-provider-consumed-site");
            for(unsigned i=0;i<out.definitions;++i)
                if(out.functions[i].symbol==d.symbol||out.functions[i].function==d.function)
                    return fail("source-provider-duplicate");
            out.functions[out.definitions++]=d;
        }
    } else {
        if(layout||sites.provider_layout.observed()||!sites.providers.empty()||
           sites.reads.size()!=6||sites.lexical_locals.size()!=4)return fail("source-caller-site-coverage");
        const auto& first=caller->reads[0];
        out.functions[0]=bind(first.function);out.functions[1]=bind(first.boolean_getter);
        const auto* body=native_program_bound_definition(p,out.functions[0]);
        if(!body||!native_program_bound_definition(p,out.functions[1])||
           out.functions[0].symbol==out.functions[1].symbol||out.functions[0].function==out.functions[1].function)
            return fail("source-caller-definition");
        out.definitions=2;out.caller=out.functions[0].symbol;out.tag=out.functions[1].symbol;
        for(const auto& l:sites.lexical_locals) {
            if(l.ordinal>=out.owners.size()||out.owners[l.ordinal].slot!=kNoId||l.caller!=out.caller||
               !l.source_identity||l.slot>=body->body->slots.size()||
               body->body->slots[l.slot].type!=Type::object(24,3)||l.callee>=p.symbols.size())
                return fail("source-caller-owner-identity");
            for(const auto& owner:out.owners)if(owner.slot==l.slot)return fail("source-caller-owner-duplicate");
            out.owners[l.ordinal]={l.slot,l.callee,l.ordinal};
        }
        unsigned used=0,n=0;
        for(const auto& r:caller->reads) {
            if(r.function!=first.function||r.boolean_getter!=first.boolean_getter||!r.owner||
               !r.leaf||!r.lexical_initializer||!r.lexical_scope||r.lexical_ordinal>=out.owners.size())
                return fail("source-caller-plan-identity");
            const auto& owner=out.owners[r.lexical_ordinal];
            if(owner.slot==kNoId||owner.provider!=lowering.existing_function_symbol(r.callee))
                return fail("source-caller-provider-symbol");
            if(r.nested&&(!r.nested->data_member||r.nested->data_member->ordinal>1))
                return fail("source-caller-nested-field");
            const uint64_t offset=r.nested?8u*r.nested->data_member->ordinal:0;
            const unsigned width=r.nested&&!offset?1:8,depth=r.nested?3:2;
            unsigned match=6;
            for(unsigned j=0;j<sites.reads.size();++j) {
                const auto& q=sites.reads[j];
                if(q.caller!=out.caller||q.callee!=owner.provider||q.destination!=owner.slot||
                   q.boolean_getter!=out.tag||q.guard_bit!=r.guard_bit||q.field.offset!=offset||
                   q.field.width!=width||q.field.depth!=depth)continue;
                if(match!=6)return fail("source-caller-ambiguous-read");
                match=j;
            }
            if(match==6||(used&(1u<<match)))return fail("source-caller-read-identity");
            const auto& q=sites.reads[match];
            if(q.field.instruction>=body->body->instructions.size()||
               body->body->instructions[q.field.instruction].op!=Opcode::Load)
                return fail("source-caller-actual-read");
            for(unsigned j=0;j<n;++j)if(out.reads[j].field.instruction==q.field.instruction)
                return fail("source-caller-duplicate-read");
            used|=1u<<match;out.reads[n++]=q;
        }
        if(used!=63)return fail("source-caller-read-coverage");
    }
    out.error=nullptr;return out;
}

struct NativeProgramSourceBridge {
    const char* error="no-source-bridge";
    const lowir::Program* program=nullptr;
    std::array<lowir::SymbolId,3> providers{lowir::kNoId,lowir::kNoId,lowir::kNoId};
    lowir::SymbolId caller=lowir::kNoId,tag=lowir::kNoId,layout=lowir::kNoId;
    std::array<NativeProgramBoundOwner,4> owners{};
    std::array<NativeProgramReadSite,6> reads{};
    bool observed()const{return error==nullptr;}
    static constexpr bool final_admission=false;
};
// Both source arenas may now be destroyed. Numeric identities are joined
// only against the same live finished Program and actual consumed sites.
inline NativeProgramSourceBridge join_native_program_source_bridge(
        const lowir::Program& p,const NativeProgramSites& sites,const NativeProgramSourceUnitCapture& provider,
        const NativeProgramSourceUnitCapture& caller) {
    using namespace lowir;
    NativeProgramSourceBridge out;
    const auto fail=[&](const char* why){out.error=why;return out;};
    if(!provider.observed()||!caller.observed()||provider.program!=&p||caller.program!=&p||
       provider.unit!=0||caller.unit!=1||provider.role!=NativeProgramSourceRole::provider||
       caller.role!=NativeProgramSourceRole::caller||provider.source.empty()||caller.source.empty()||
       provider.source==caller.source||provider.source!=sites[0].source||caller.source!=sites[1].source||
       provider.definitions!=3||caller.definitions!=2)
        return fail("source-bridge-unit-identity");
    if(sites[0].providers.size()!=3||sites[1].reads.size()!=6||sites[1].lexical_locals.size()!=4||
       !sites[0].reads.empty()||!sites[0].lexical_locals.empty()||!sites[1].providers.empty()||
       !sites[0].provider_layout.observed()||sites[1].provider_layout.observed()||
       provider.layout!=sites[0].provider_layout.symbol||provider.layout>=p.symbols.size()||
       p.symbols[provider.layout].kind!=SymbolKind::GlobalDefinition||
       caller.caller!=caller.functions[0].symbol||caller.tag!=caller.functions[1].symbol)
        return fail("source-bridge-actual-sites");
    std::array<NativeProgramBoundDefinition,5> definitions{
        provider.functions[0],provider.functions[1],provider.functions[2],caller.functions[0],caller.functions[1]};
    for(unsigned i=0;i<definitions.size();++i) {
        if(!native_program_bound_definition(p,definitions[i])||definitions[i].symbol==provider.layout)
            return fail("source-bridge-definition");
        for(unsigned j=0;j<i;++j)if(definitions[i].symbol==definitions[j].symbol||
            definitions[i].function==definitions[j].function)return fail("source-bridge-duplicate-definition");
        if(i<3) {
            unsigned n=0;
            for(const auto& row:sites[0].providers)if(row.symbol==definitions[i].symbol&&
                row.lifetime.source_identity&&row.lifetime.symbol==row.symbol)++n;
            if(n!=1)return fail("source-bridge-provider-site");
            out.providers[i]=definitions[i].symbol;
        }
    }
    unsigned fn=0,glob=0;
    for(SymbolId i=0;i<p.symbols.size();++i) {
        const auto& s=p.symbols[i];
        if(s.kind==SymbolKind::FunctionDefinition) {
            bool found=false;for(const auto& d:definitions)if(d.symbol==i)found=true;
            if(!found)return fail("source-bridge-extra-definition");++fn;
        } else if(s.kind==SymbolKind::GlobalDefinition) {
            if(i!=provider.layout)return fail("source-bridge-extra-global");++glob;
        }
    }
    if(fn!=5||glob!=1)return fail("source-bridge-closed-definitions");
    std::array<unsigned,3> uses{};
    for(unsigned i=0;i<caller.owners.size();++i) {
        const auto& owner=caller.owners[i];unsigned n=0,j=0;
        if(owner.ordinal!=i||owner.slot==kNoId)return fail("source-bridge-owner-identity");
        for(unsigned k=0;k<i;++k)if(caller.owners[k].slot==owner.slot)return fail("source-bridge-owner-duplicate");
        while(j<out.providers.size()&&out.providers[j]!=owner.provider)++j;
        if(j==out.providers.size())return fail("source-bridge-unresolved-provider");
        ++uses[j];
        for(const auto& l:sites[1].lexical_locals)if(l.ordinal==i&&l.slot==owner.slot&&
            l.caller==caller.caller&&l.callee==owner.provider&&l.source_identity)++n;
        if(n!=1)return fail("source-bridge-owner-site");
    }
    for(unsigned i=0;i<out.providers.size();++i) {
        unsigned expected=0;
        for(const auto& row:sites[0].providers)if(row.symbol==out.providers[i])expected=row.error?1:2;
        if(uses[i]!=expected)return fail("source-bridge-provider-owner-count");
    }
    unsigned matched=0;
    for(const auto& r:caller.reads) {
        unsigned j=0,n=0;
        for(const auto& owner:caller.owners)if(owner.slot==r.destination&&owner.provider==r.callee)++n;
        if(n!=1||r.caller!=caller.caller||r.boolean_getter!=caller.tag)
            return fail("source-bridge-read-owner");
        while(j<sites[1].reads.size()&&!native_program_same_read(r,sites[1].reads[j]))++j;
        if(j==sites[1].reads.size()||(matched&(1u<<j)))return fail("source-bridge-read-site");
        matched|=1u<<j;
    }
    if(matched!=63)return fail("source-bridge-read-coverage");
    out.program=&p;out.caller=caller.caller;out.tag=caller.tag;out.layout=provider.layout;
    out.owners=caller.owners;out.reads=caller.reads;out.error=nullptr;return out;
}

// Identity reconciliation only: existing real preopt predicates do their
// own semantic/CFG/ABI work; physical checks consume this same Program.
inline const char* native_program_source_bridge_preopt(const lowir::Program& p,
        const NativeProgramSourceBridge& bridge,const NativeProgramCallerAbiSeal& seal) {
    if(!bridge.observed()||bridge.program!=&p||!seal.formal_attempted||
       !seal.observed()||!seal.control.observed()||!seal.provider_machine.observed()||
       !seal.layout.observed()||!seal.scoped_lifetime.observed()||seal.caller!=bridge.caller||
       seal.scoped_lifetime.caller!=bridge.caller||seal.layout.symbol!=bridge.layout||seal.count!=8)
        return "source-bridge-preopt-prerequisite";
    for(const auto id:bridge.providers) {
        unsigned n=0;for(const auto& row:seal.provider_machine.rows)if(row.symbol==id)++n;
        if(n!=1)return "source-bridge-preopt-provider";
    }
    for(const auto& owner:bridge.owners) {
        unsigned providers=0,tags=0;
        for(const auto& row:seal.sites)if(row.slot==owner.slot) {
            providers+=row.provider&&row.callee==owner.provider;
            tags+=!row.provider&&row.callee==bridge.tag;
        }
        if(providers!=1||tags!=1)return "source-bridge-preopt-owner";
    }
    for(const auto& r:bridge.reads) {
        unsigned n=0;for(const auto& q:seal.control.reads)if(q.slot==r.destination&&
            q.inst==r.field.instruction&&q.width==r.field.width&&q.offset==r.field.offset)++n;
        if(n!=1)return "source-bridge-preopt-read";
    }
    return nullptr;
}
} // namespace cxc::gpu_compile
