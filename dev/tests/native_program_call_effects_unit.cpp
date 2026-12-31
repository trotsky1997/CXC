// SPDX-License-Identifier: Apache-2.0
// Synthetic in-memory summary/identity inputs, not executed target code.
#include "gpu_compile/native_program_call_effects.hpp"
#include <cassert>
#include <iostream>
using namespace cxc::gpu_compile;
namespace {
struct Fixture {
    NativeProgramReturnHandoff handoff;
    NativeProgramNormalRegions normal;
    LowirFacts facts;
    Fixture(){
        handoff.error=nullptr;handoff.owners=4;handoff.provider_closures=3;
        handoff.provider_destructors=11;handoff.caller_destructors=12;
        normal.error=nullptr;normal.owner_count=4;normal.caller=5;
        for(unsigned i=0;i<5;++i) {
            const auto symbol=i+1;const bool caller=symbol==5;
            facts.call_graph.functions.push_back(symbol);
            LowirCallComponent component;component.functions.push_back(symbol);facts.call_graph.components.push_back(component);
            LowirInterproceduralFunctionEffects e;e.symbol=symbol;e.component=i;e.local_summary_available=true;
            e.intrinsic.calls=e.propagated.calls=caller;e.local.calls=caller?8:0;e.local.may_unwind_calls=caller?4:0;
            if(caller)e.reachable_definitions={1,2,3,4,5};else e.reachable_definitions={symbol};
            facts.interprocedural_effects.functions.push_back(e);
            LowirFunctionFacts f;f.symbol=symbol;f.effect_summary=e.local;facts.functions.push_back(std::move(f));
        }
        for(unsigned i=0;i<4;++i) {
            auto& x=handoff.handoffs[i];auto& o=normal.owners[i];x.slot=o.slot=i;
            x.provider=o.provider=i<2?3:i-1;x.call=o.provider_call=10+i*4;
            o.tag_accessor=4;o.tag_call=o.provider_call+2;
            for(bool provider:{true,false}) {
                const auto callee=provider?o.provider:o.tag_accessor;
                const auto call=provider?o.provider_call:o.tag_call;
                LowirCallEdge edge{5,callee,call,LowirCallTargetKind::defined_function};
                facts.call_graph.edges.push_back(edge);facts.call_graph.recursive_edges.push_back(0);
                facts.functions[4].local.calls.push_back({call,callee,true,true,true,provider,false});
                if(provider)facts.functions[4].local.exception_sites.push_back({call,lowir::Opcode::Call,{}});
                LowirEffectCallCoverage c;c.caller=5;c.callee=callee;c.instruction=call;c.target_kind=edge.target_kind;
                c.boundary_present=c.uses_local_summary=true;c.may_unwind=false;
                facts.interprocedural_effects.calls.push_back(c);
                LowirCallEffectProjection x;x.coverage=c;x.uses_propagated_effects=x.body_coverage_complete=x.all_nonlocal_boundaries_present=true;
                x.may_unwind=false;facts.call_effect_coverage.calls.push_back(x);
                LowirUnwindCallSite u;u.edge=edge;u.has_effect_coverage=u.has_local_facts=true;u.effects=c;facts.unwind_calls.calls.push_back(u);
            }
        }
    }
    NativeProgramCallEffectReconciliation run(){return observe_native_program_call_effects(handoff,normal,facts);}
};
template<class M>void reject(M m){Fixture f;m(f);assert(!f.run().observed());}
}
int main() {
    Fixture f;auto r=f.run();assert(r.observed()&&r.definitions==5&&r.leaf_definitions==4&&r.calls==8&&
        r.local_may_unwind==4&&r.local_exception_sites==4&&r.projected_no_unwind==8&&r.unknown_declarations==8&&r.without_local_handlers==8);
    std::swap(f.facts.interprocedural_effects.calls[0],f.facts.interprocedural_effects.calls[7]);
    std::swap(f.facts.unwind_calls.calls[0],f.facts.unwind_calls.calls[7]);assert(f.run().observed());
    reject([](auto& f){f.handoff.error="missing";});
    reject([](auto& f){f.normal.owners[0].tag_accessor=3;});
    reject([](auto& f){f.facts.call_graph.recursive_edges[0]=1;});
    reject([](auto& f){f.facts.call_graph.edges[0].target_kind=LowirCallTargetKind::external_function;});
    reject([](auto& f){f.facts.interprocedural_effects.body_coverage_complete=false;});
    reject([](auto& f){f.facts.interprocedural_effects.functions[0].recursive=true;});
    reject([](auto& f){f.facts.interprocedural_effects.functions[0].propagated.may_unwind=true;});
    reject([](auto& f){f.facts.interprocedural_effects.functions[0].intrinsic.explicit_throw=true;});
    reject([](auto& f){f.facts.interprocedural_effects.functions[0].reachable_definitions.push_back(4);});
    reject([](auto& f){f.facts.functions[0].local.calls.push_back({});});
    reject([](auto& f){f.facts.functions[4].local.calls[0].may_unwind=false;});
    reject([](auto& f){f.facts.functions[4].local.calls[0].no_return=true;});
    reject([](auto& f){f.facts.functions[4].local.exception_sites.pop_back();});
    reject([](auto& f){f.facts.functions[4].local.exception_sites[0].opcode=lowir::Opcode::Throw;});
    reject([](auto& f){f.facts.functions[4].eh_regions.markers.push_back({});});
    reject([](auto& f){f.facts.interprocedural_effects.calls[0].uses_local_summary=false;});
    reject([](auto& f){f.facts.call_effect_coverage.calls[0].may_unwind=true;});
    reject([](auto& f){f.facts.call_effect_coverage.calls[0].all_nonlocal_boundaries_present=false;});
    reject([](auto& f){f.facts.unwind_calls.calls[0].boundary=LowirUnwindBoundary::noexcept_boundary;});
    reject([](auto& f){f.facts.unwind_calls.calls[0].handlers.push_back({});});
    reject([](auto& f){f.facts.unwind_calls.calls[0].local_exits_truncated=true;});
    reject([](auto& f){f.facts.call_effect_coverage.calls[0]=f.facts.call_effect_coverage.calls[1];});
    std::cout<<"normal Program effect reconciliation 2 shapes + 22 mutations\n";
}
