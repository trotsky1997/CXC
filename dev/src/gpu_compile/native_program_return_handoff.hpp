// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_normal_regions.hpp"
#include "gpu_compile/native_strict_expected_provider_lifetime.hpp"
namespace cxc { namespace gpu_compile {
// Actual Program-local value payloads from independent provider body,
// source lifetime and normal caller memory/guard/lexical observations.
// No sema pointers, JSON authority, exceptional or general init transfer.
struct NativeProgramProviderClosure {
    NativeProgramProviderSite site;
    NativeProgramProviderWrites writes;
    bool lifetime_observed=false;
};
struct NativeProgramReturnHandoffOwner {
    lowir::SlotId slot=lowir::kNoId;
    unsigned ordinal=0;
    lowir::SymbolId provider=lowir::kNoId;
    lowir::InstId call=lowir::kNoId,returned=lowir::kNoId,last_store=lowir::kNoId;
    unsigned regions=0,reads=0;
};
struct NativeProgramReturnHandoff {
    const char* error="prerequisite";
    unsigned provider_closures=0,provider_destructors=0,owners=0,caller_destructors=0,regions=0,reads=0;
    std::array<NativeProgramReturnHandoffOwner,4> handoffs{};
    bool observed()const{return error==nullptr;}
};
inline NativeProgramReturnHandoff observe_native_program_return_handoff(
        const NativeProgramCallerMemory& memory,const NativeProgramNormalRegions& normal,
        const std::array<NativeProgramProviderClosure,3>& providers,
        const std::vector<NativeProgramLexicalLocal>& lexical,const std::array<bool,4>& verified) {
    using namespace lowir;
    const auto fail=[](const char* why){NativeProgramReturnHandoff r;r.error=why;return r;};
    if(!memory.observed()||!normal.observed()||normal.caller!=memory.caller||
       memory.caller==kNoId||memory.owners!=4||memory.calls!=8||memory.reads!=6||
       memory.pointer_temps!=30||memory.address_roots!=14||memory.indices!=16||
       normal.owner_count!=4||normal.region_count!=10||normal.tag_count!=4||normal.read_count!=6||
       lexical.size()!=4)return fail("prerequisite");
    const auto same_field=[](const NativeProgramFieldSite& a,const NativeProgramFieldSite& b) {
        return a.instruction==b.instruction&&a.offset==b.offset&&a.width==b.width&&a.depth==b.depth;
    };
    NativeProgramReturnHandoff result;
    unsigned errors=0,values=0;
    std::array<unsigned,3> provider_uses{};
    for(unsigned i=0;i<providers.size();++i) {
        const auto& p=providers[i];const auto& site=p.site;const auto& life=site.lifetime;const auto& w=p.writes;
        if(!p.lifetime_observed||!w.observed()||!life.observed||!life.source_identity||
           site.symbol==kNoId||w.symbol!=site.symbol||life.symbol!=site.symbol||
           life.returned!=w.returned||w.returned==kNoId||
           w.error_alternative!=site.error||w.regions!=site.count||site.count!=(site.error?3:2)||
           life.destructor_checks!=(site.error?4:3))return fail("provider closure");
        for(unsigned j=0;j<i;++j)if(providers[j].site.symbol==site.symbol)return fail("provider duplicate");
        for(unsigned j=0;j<site.count;++j)if(!same_field(site.stores[j],w.stores[j]))return fail("provider store");
        if(site.error)++errors;else ++values;
        ++result.provider_closures;result.provider_destructors+=life.destructor_checks;
    }
    if(errors!=2||values!=1||result.provider_destructors!=11)return fail("provider closure totals");
    unsigned seen_slots=0,seen_ordinals=0;
    for(const auto& l:lexical) {
        if(l.slot>=4||l.ordinal>=4||!verified[l.slot]||
           (seen_slots&(1u<<l.slot))||(seen_ordinals&(1u<<l.ordinal))||
           l.caller!=normal.caller||!l.source_identity||l.destructor_checks!=3||
           l.cleanup_first||l.cleanup_before||l.cleanup_after||l.full_expression_region||
           l.inert||l.destroyed||l.returned_local||l.static_or_reference||
           l.start_block==kNoId||l.start_block!=l.end_block||l.start_after!=kNoId)
            return fail("caller lexical closure");
        for(auto d:l.destructor_symbols)if(d!=kNoId)return fail("caller destructor material");
        seen_slots|=1u<<l.slot;seen_ordinals|=1u<<l.ordinal;
        const auto& o=normal.owners[l.slot];
        if(o.slot!=l.slot||o.provider!=l.callee||o.provider_call!=l.last||
           o.provider_call==kNoId||o.tag_call==kNoId||o.tag_call==o.provider_call||
           o.guard_branch==kNoId||o.continuation==kNoId||o.tag_accessor==kNoId)
            return fail("caller destination binding");
        for(const auto& x:result.handoffs)if(x.call==o.provider_call)return fail("duplicate caller construction");
        unsigned match=providers.size();
        for(unsigned i=0;i<providers.size();++i)if(providers[i].site.symbol==o.provider)match=i;
        if(match==providers.size())return fail("caller provider");
        const auto& p=providers[match];const auto& w=p.writes;
        if(o.provider_return!=w.returned||o.write_count!=w.regions||
           o.tag_bit!=(p.site.error?0:1))return fail("caller normal return association");
        for(unsigned i=0;i<o.write_count;++i)
            if(!same_field(o.writes[i],w.stores[i]))return fail("caller normal store association");
        ++provider_uses[match];
        auto& x=result.handoffs[l.slot];
        x={l.slot,l.ordinal,o.provider,o.provider_call,o.provider_return,o.writes[o.write_count-1].instruction,o.write_count,0};
        ++result.owners;result.caller_destructors+=l.destructor_checks;result.regions+=o.write_count;
    }
    if(seen_slots!=15||seen_ordinals!=15||result.owners!=4||result.regions!=10||
       result.caller_destructors!=12)return fail("caller construction totals");
    for(unsigned i=0;i<provider_uses.size();++i)
        if(provider_uses[i]!=(providers[i].site.error?1:2))return fail("provider call multiplicity");
    unsigned consumed=0;
    for(const auto& read:normal.reads) {
        if(read.slot>=4||read.provider!=result.handoffs[read.slot].provider||
           read.caller_read==kNoId)return fail("normal read identity");
        const auto& owner=normal.owners[read.slot];
        if(read.provider_call!=owner.provider_call||read.tag_call!=owner.tag_call||
           read.branch!=owner.guard_branch||read.read_block==kNoId)return fail("normal read guard identity");
        unsigned match=memory.bindings.size();
        for(unsigned j=0;j<memory.bindings.size();++j) {
            const auto& m=memory.bindings[j];
            if(m.site.field.instruction!=read.caller_read)continue;
            if(match!=memory.bindings.size()||m.site.caller!=normal.caller||m.site.callee!=read.provider||
               m.site.destination!=read.slot||m.site.boolean_getter!=owner.tag_accessor||
               m.site.guard_bit!=owner.tag_bit||m.provider!=owner.provider_call||m.tag!=owner.tag_call||
               m.site.field.offset!=read.offset||m.site.field.width!=read.width)return fail("normal read memory identity");
            match=j;
        }
        if(match==memory.bindings.size()||(consumed&(1u<<match)))return fail("normal read duplicate");
        consumed|=1u<<match;
        unsigned fields=0;
        for(unsigned i=0;i+1<owner.write_count;++i) {
            const auto& w=owner.writes[i];
            fields+=w.instruction==read.provider_store&&w.offset==read.offset&&w.width==read.width;
        }
        if(fields!=1)return fail("normal read store coverage");
        ++result.handoffs[read.slot].reads;++result.reads;
    }
    if(consumed!=63||result.reads!=6)return fail("normal read totals");
    for(const auto& x:result.handoffs)if(x.reads+1!=x.regions)return fail("owner read coverage");
    result.error=nullptr;return result;
}
} }
