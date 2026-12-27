// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "gpu_compile/native_program_return_handoff.hpp"
#include "gpu_compile/lowir_facts.hpp"
namespace cxc { namespace gpu_compile {
// Observation of a precisely reconciled same-Program call closure.
// Both conservative local and projected effect facts are retained; no
// noexcept, exception edge, initialized state or ABI claim.
struct NativeProgramCallEffectRow {
    lowir::SlotId slot=lowir::kNoId;
    lowir::SymbolId callee=lowir::kNoId;
    lowir::InstId call=lowir::kNoId;
    bool provider=false,local_may_unwind=true,projected_may_unwind=true,unknown_declaration=true;
};
struct NativeProgramCallEffectReconciliation {
    const char* error="handoff";
    unsigned definitions=0,leaf_definitions=0,calls=0,local_may_unwind=0,local_exception_sites=0,
        projected_no_unwind=0,unknown_declarations=0,without_local_handlers=0;
    std::array<NativeProgramCallEffectRow,8> rows{};
    bool observed()const{return error==nullptr;}
};
inline NativeProgramCallEffectReconciliation observe_native_program_call_effects(
        const NativeProgramReturnHandoff& handoff,const NativeProgramNormalRegions& normal,
        const LowirFacts& facts) {
    using namespace lowir;
    const auto fail=[](const char* why){NativeProgramCallEffectReconciliation r;r.error=why;return r;};
    if(!handoff.observed()||!normal.observed()||handoff.owners!=4||handoff.provider_closures!=3||
       handoff.provider_destructors!=11||handoff.caller_destructors!=12||normal.owner_count!=4||
       normal.caller==kNoId||!facts.ok)return fail("handoff");
    const auto caller=normal.caller;const auto tag=normal.owners[0].tag_accessor;
    if(tag==kNoId||tag==caller)return fail("call identities");
    std::array<SymbolId,5> symbols{caller,tag,kNoId,kNoId,kNoId};unsigned count=2;
    unsigned slots=0;
    for(const auto& x:handoff.handoffs) {
        if(x.slot>=4||(slots&(1u<<x.slot)))return fail("call owner");
        slots|=1u<<x.slot;
        const auto& o=normal.owners[x.slot];
        if(o.slot!=x.slot||o.provider!=x.provider||o.provider_call!=x.call||o.tag_accessor!=tag||
           x.provider==kNoId||x.provider==caller||x.provider==tag||x.call==kNoId||
           o.tag_call==kNoId||o.tag_call==x.call)return fail("call identities");
        bool seen=false;for(unsigned i=0;i<count;++i)seen|=symbols[i]==x.provider;
        if(!seen){if(count==symbols.size())return fail("call identities");symbols[count++]=x.provider;}
    }
    if(slots!=15||count!=5)return fail("call identities");
    const auto& graph=facts.call_graph;const auto& effects=facts.interprocedural_effects;
    if(graph.functions.size()!=5||graph.components.size()!=5||graph.edges.size()!=8||
       graph.recursive_edges.size()!=8||effects.functions.size()!=5||effects.calls.size()!=8||
       facts.functions.size()!=5||facts.call_effect_coverage.calls.size()!=8||facts.unwind_calls.calls.size()!=8||
       !effects.body_coverage_complete||!effects.all_nonlocal_boundaries_present||
       !effects.unavailable_definitions.empty())return fail("program closure");
    for(auto recursive:graph.recursive_edges)if(recursive)return fail("recursive edge");
    const auto quiet=[](const LowirEffectDomain& d,bool has_calls) {
        return d.calls==has_calls&&!d.may_unwind&&!d.atomics&&!d.explicit_throw&&!d.explicit_resume&&!d.declared_noreturn_call;
    };
    NativeProgramCallEffectReconciliation result;
    for(auto symbol:symbols) {
        const bool is_caller=symbol==caller;
        unsigned ids=0,components=0;std::size_t component=graph.components.size();
        for(auto id:graph.functions)ids+=id==symbol;
        for(unsigned i=0;i<graph.components.size();++i) {
            const auto& c=graph.components[i];
            if(c.kind!=LowirCallComponentKind::acyclic||c.functions.size()!=1)return fail("recursive component");
            if(c.functions[0]==symbol){component=i;++components;}
        }
        if(ids!=1||components!=1)return fail("definition identity");
        const LowirInterproceduralFunctionEffects* summary=nullptr;
        for(const auto& f:effects.functions)if(f.symbol==symbol) {
            if(summary)return fail("duplicate effect summary");summary=&f;
        }
        if(!summary||summary->component!=component||!summary->local_summary_available||
           summary->recursive||summary->reaches_recursion||!summary->body_coverage_complete||
           !summary->all_nonlocal_boundaries_present||!summary->uncovered_calls.empty()||
           !quiet(summary->intrinsic,is_caller)||!quiet(summary->propagated,is_caller)||
           summary->local.calls!=(is_caller?8:0)||summary->local.may_unwind_calls!=(is_caller?4:0)||
           summary->local.unknown_calls||summary->local.atomic_operations)return fail("definition effect closure");
        if(summary->reachable_definitions.size()!=(is_caller?5:1))return fail("reachable definitions");
        for(auto expected:symbols) {
            unsigned matched=0;for(auto actual:summary->reachable_definitions)matched+=actual==expected;
            if(matched!=(is_caller||expected==symbol?1:0))return fail("reachable definitions");
        }
        const LowirFunctionFacts* local=nullptr;
        for(const auto& f:facts.functions)if(f.symbol==symbol) {
            if(local)return fail("duplicate local facts");local=&f;
        }
        if(!local||local->local.calls.size()!=(is_caller?8:0)||local->local.exception_sites.size()!=(is_caller?4:0)||
           local->effect_summary.calls!=(is_caller?8:0)||local->effect_summary.may_unwind_calls!=(is_caller?4:0)||
           local->effect_summary.unknown_calls||local->effect_summary.atomic_operations||
           !local->eh_regions.markers.empty()||!local->exception_flow.paths.empty()||!local->exception_flow.issues.empty()||
           local->cleanup_exits.truncated||!local->cleanup_exits.rows.empty())return fail("local effect or EH material");
        ++result.definitions;
        if(!is_caller)++result.leaf_definitions;
    }
    const LowirFunctionFacts* local=nullptr;
    for(const auto& f:facts.functions)if(f.symbol==caller)local=&f;
    if(!local)return fail("caller local facts");
    const auto edge_matches=[&](const LowirCallEdge& edge,SymbolId callee,InstId call) {
        return edge.caller==caller&&edge.callee==callee&&edge.instruction==call&&edge.target_kind==LowirCallTargetKind::defined_function;
    };
    const auto coverage_matches=[&](const LowirEffectCallCoverage& x,SymbolId callee,InstId call) {
        return x.caller==caller&&x.callee==callee&&x.instruction==call&&
            x.target_kind==LowirCallTargetKind::defined_function&&x.boundary_present&&x.uses_local_summary&&
            !x.unavailable_definition&&x.may_read&&x.may_write&&!x.may_unwind&&!x.declared_noreturn;
    };
    for(const auto& owner:normal.owners)for(bool provider:{true,false}) {
        const auto callee=provider?owner.provider:owner.tag_accessor;
        const auto call=provider?owner.provider_call:owner.tag_call;
        for(unsigned i=0;i<result.calls;++i)if(result.rows[i].call==call)return fail("duplicate call");
        unsigned edges=0,local_calls=0,exception_sites=0,raw=0,projected=0,unwind=0;
        for(const auto& e:graph.edges)if(e.instruction==call) {
            if(!edge_matches(e,callee,call))return fail("direct edge");++edges;
        }
        for(const auto& x:local->local.calls)if(x.instruction==call) {
            if(x.callee!=callee||!x.boundary_known||!x.may_read||!x.may_write||
               x.may_unwind!=provider||x.no_return)return fail("conservative local call");
            ++local_calls;
        }
        for(const auto& x:local->local.exception_sites)if(x.instruction==call) {
            if(!provider||x.opcode!=Opcode::Call)return fail("local exception site");
            ++exception_sites;
        }
        for(const auto& x:effects.calls)if(x.instruction==call) {
            if(!coverage_matches(x,callee,call))return fail("actual effect coverage");++raw;
        }
        for(const auto& x:facts.call_effect_coverage.calls)if(x.coverage.instruction==call) {
            if(!coverage_matches(x.coverage,callee,call)||!x.uses_propagated_effects||
               !x.body_coverage_complete||!x.all_nonlocal_boundaries_present||
               !x.may_read||!x.may_write||x.may_unwind)return fail("projected effect coverage");
            ++projected;
        }
        for(const auto& x:facts.unwind_calls.calls)if(x.edge.instruction==call) {
            if(!edge_matches(x.edge,callee,call)||x.boundary!=LowirUnwindBoundary::unknown||
               x.conflicting_declarations||!x.has_effect_coverage||!coverage_matches(x.effects,callee,call)||
               !x.has_local_facts||x.local_exits_truncated||!x.local_issues.empty()||!x.handlers.empty())
                return fail("unwind declaration/local evidence");
            ++unwind;
        }
        if(edges!=1||local_calls!=1||exception_sites!=(provider?1:0)||raw!=1||projected!=1||unwind!=1)
            return fail("call coverage");
        result.rows[result.calls++]={owner.slot,callee,call,provider,provider,false,true};
        result.local_may_unwind+=provider;result.local_exception_sites+=exception_sites;
        ++result.projected_no_unwind;++result.unknown_declarations;++result.without_local_handlers;
    }
    if(result.definitions!=5||result.leaf_definitions!=4||result.calls!=8||result.local_may_unwind!=4||
       result.local_exception_sites!=4||result.projected_no_unwind!=8||result.unknown_declarations!=8||
       result.without_local_handlers!=8)return fail("effect reconciliation totals");
    result.error=nullptr;return result;
}
} }
