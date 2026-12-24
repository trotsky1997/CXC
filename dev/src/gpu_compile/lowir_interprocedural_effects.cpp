#include "lowir_interprocedural_effects.hpp"
#include <algorithm>
#include <map>
#include <set>

namespace cxc { namespace gpu_compile {
namespace {
void join(LowirEffectDomain& target,const LowirEffectDomain& source) {
    target.local_reads|=source.local_reads; target.local_writes|=source.local_writes;
    target.nonlocal_reads|=source.nonlocal_reads; target.nonlocal_writes|=source.nonlocal_writes;
    target.calls|=source.calls; target.may_unwind|=source.may_unwind; target.atomics|=source.atomics;
    target.explicit_throw|=source.explicit_throw; target.explicit_resume|=source.explicit_resume;
    target.declared_noreturn_call|=source.declared_noreturn_call;
}
LowirEffectDomain domain(const LowirEffectSummary& summary) {
    LowirEffectDomain result;
    result.local_reads=summary.local_reads!=0; result.local_writes=summary.local_writes!=0;
    result.nonlocal_reads=summary.unknown_reads!=0; result.nonlocal_writes=summary.unknown_writes!=0;
    result.calls=summary.calls!=0; result.may_unwind=summary.may_unwind_calls!=0;
    result.atomics=summary.atomic_operations!=0;
    return result;
}
void remove_one(std::size_t& value) { if(value) --value; }
const lowir::FunctionBody* body_for(const lowir::Program& program,lowir::SymbolId id) {
    if(id>=program.symbols.size()) return nullptr;
    const auto& symbol=program.symbols[id];
    if(symbol.kind!=lowir::SymbolKind::FunctionDefinition || symbol.detail>=program.functions.size())
        return nullptr;
    return program.functions[symbol.detail].body.get();
}
}
LowirInterproceduralEffects analyze_lowir_interprocedural_effects(
    const lowir::Program& program,const LowirCallGraph& graph,
    const std::vector<LowirFunctionEffectInput>& inputs) {
    LowirInterproceduralEffects result;
    const auto missing=static_cast<std::size_t>(-1);
    std::map<lowir::SymbolId,const LowirFunctionEffectInput*> input_by_symbol;
    for(const auto& input:inputs) input_by_symbol.emplace(input.symbol,&input);
    std::map<lowir::SymbolId,std::size_t> function_index,component_of;
    for(std::size_t c=0;c<graph.components.size();++c)
        for(auto symbol:graph.components[c].functions) component_of.emplace(symbol,c);
    for(lowir::SymbolId symbol=0;symbol<program.symbols.size();++symbol)
        if(program.symbols[symbol].kind==lowir::SymbolKind::FunctionDefinition && !body_for(program,symbol))
            result.unavailable_definitions.push_back(symbol);
    for(auto symbol:graph.functions) {
        LowirInterproceduralFunctionEffects function; function.symbol=symbol;
        const auto component=component_of.find(symbol);
        if(component!=component_of.end()) {
            function.component=component->second;
            function.recursive=graph.components[function.component].kind==LowirCallComponentKind::recursive;
        }
        const auto input=input_by_symbol.find(symbol);
        function.local_summary_available=input!=input_by_symbol.end() && input->second->available;
        if(function.local_summary_available) function.local=input->second->local;
        else function.body_coverage_complete=false;
        function_index.emplace(symbol,result.functions.size());
        result.functions.push_back(std::move(function));
    }
    // The graph and local facts refer to the same laid-out instruction chain.
    // Keep owning source locations and the actual declared boundary per site.
    std::map<std::pair<lowir::SymbolId,lowir::InstId>,std::size_t> call_by_site;
    for(const auto& edge:graph.edges) {
        LowirEffectCallCoverage call;
        call.caller=edge.caller; call.callee=edge.callee; call.instruction=edge.instruction;
        call.target_kind=edge.target_kind;
        const auto local=input_by_symbol.find(edge.caller);
        const LocalCallEffect* observed=nullptr;
        if(local!=input_by_symbol.end() && local->second->available)
            for(const auto& effect:local->second->calls) if(effect.instruction==edge.instruction) {
                observed=&effect; break;
            }
        const auto* body=body_for(program,edge.caller);
        if(body && edge.instruction<body->instructions.size()) {
            const auto& instruction=body->instructions[edge.instruction];
            call.location=body->location_of(instruction);
            if(call.location.file && call.location.file<program.names.size())
                call.source_file=program.spelling(call.location.file);
            if(!observed) {
                if(const auto* signature=program.call_boundary(instruction)) {
                    call.boundary_present=true;
                    call.may_read=signature->boundary.effects!=ir_model::CFXM_READNONE;
                    call.may_write=signature->boundary.effects==ir_model::CFXM_DEFAULT;
                    call.may_unwind=signature->boundary.unwind!=ir_model::CUM_NO;
                    call.declared_noreturn=signature->boundary.returns==ir_model::CRM_NORETURN;
                }
            }
        }
        if(observed) {
            call.boundary_present=observed->boundary_known;
            call.may_read=observed->may_read; call.may_write=observed->may_write;
            call.may_unwind=observed->may_unwind; call.declared_noreturn=observed->no_return;
        }
        const auto callee=function_index.find(edge.callee);
        call.uses_local_summary=edge.target_kind==LowirCallTargetKind::defined_function &&
            callee!=function_index.end() && result.functions[callee->second].local_summary_available;
        call.unavailable_definition=edge.callee<program.symbols.size() &&
            program.symbols[edge.callee].kind==lowir::SymbolKind::FunctionDefinition &&
            (!body_for(program,edge.callee) || !call.uses_local_summary);
        call_by_site.emplace(std::make_pair(edge.caller,edge.instruction),result.calls.size());
        result.calls.push_back(std::move(call));
    }
    for(auto& function:result.functions) {
        auto intrinsic=function.local;
        const auto input=input_by_symbol.find(function.symbol);
        if(function.local_summary_available) {
            for(const auto& call:input->second->calls) {
                const auto site=call_by_site.find({function.symbol,call.instruction});
                if(site!=call_by_site.end() && result.calls[site->second].uses_local_summary) {
                    // The raw local summary conservatively includes declaration
                    // effects at every call. For a consumed local definition,
                    // substitute its actual body closure for those estimates.
                    if(call.may_read) remove_one(intrinsic.unknown_reads);
                    if(call.may_write) remove_one(intrinsic.unknown_writes);
                    if(call.may_unwind) remove_one(intrinsic.may_unwind_calls);
                    if(!call.boundary_known) remove_one(intrinsic.unknown_calls);
                }
            }
            function.intrinsic=domain(intrinsic);
            for(const auto& site:input->second->exceptions) {
                if(site.opcode==lowir::Opcode::Throw) function.intrinsic.explicit_throw=true;
                if(site.opcode==lowir::Opcode::Resume) function.intrinsic.explicit_resume=true;
            }
            function.intrinsic.may_unwind|=function.intrinsic.explicit_throw || function.intrinsic.explicit_resume;
            for(const auto& call:input->second->calls)
                function.intrinsic.declared_noreturn_call|=call.no_return;
        } else {
            // An unavailable summary is not a proof of purity.
            function.intrinsic.nonlocal_reads=function.intrinsic.nonlocal_writes=true;
            function.intrinsic.calls=function.intrinsic.may_unwind=function.intrinsic.atomics=true;
        }
        for(const auto& call:result.calls) if(call.caller==function.symbol) {
            function.intrinsic.calls=true;
            function.intrinsic.declared_noreturn_call|=call.declared_noreturn;
            if(!call.uses_local_summary) {
                function.intrinsic.nonlocal_reads|=call.may_read;
                function.intrinsic.nonlocal_writes|=call.may_write;
                function.intrinsic.may_unwind|=call.may_unwind;
            }
        }
    }
    std::vector<std::set<std::size_t>> adjacency(graph.components.size());
    for(const auto& edge:graph.edges) if(edge.target_kind==LowirCallTargetKind::defined_function) {
        const auto from=component_of.find(edge.caller),to=component_of.find(edge.callee);
        if(from!=component_of.end() && to!=component_of.end() && from->second!=to->second)
            adjacency[from->second].insert(to->second);
    }
    // SCC closure terminates even for self/mutual recursion. Every owning
    // function contributes its intrinsic boolean domain once to each closure.
    for(auto& function:result.functions) {
        if(function.component==missing) {
            function.body_coverage_complete=false;
            function.propagated=function.intrinsic;
            function.reachable_definitions.push_back(function.symbol);
            continue;
        }
        std::set<std::size_t> reachable;
        std::vector<std::size_t> pending{function.component};
        while(!pending.empty()) {
            const auto component=pending.back(); pending.pop_back();
            if(!reachable.insert(component).second) continue;
            pending.insert(pending.end(),adjacency[component].begin(),adjacency[component].end());
        }
        std::set<lowir::SymbolId> definitions;
        for(auto component:reachable) {
            function.reaches_recursion|=graph.components[component].kind==LowirCallComponentKind::recursive;
            for(auto symbol:graph.components[component].functions) {
                definitions.insert(symbol);
                const auto input=function_index.find(symbol);
                if(input==function_index.end()) { function.body_coverage_complete=false; continue; }
                const auto& observed=result.functions[input->second];
                join(function.propagated,observed.intrinsic);
                function.body_coverage_complete&=observed.local_summary_available;
            }
        }
        function.reachable_definitions.assign(definitions.begin(),definitions.end());
        for(std::size_t c=0;c<result.calls.size();++c) {
            const auto& call=result.calls[c];
            if(!definitions.count(call.caller) || call.uses_local_summary) continue;
            function.uncovered_calls.push_back(c);
            function.body_coverage_complete=false;
            function.all_nonlocal_boundaries_present&=call.boundary_present;
        }
    }
    for(auto& call:result.calls) if(call.uses_local_summary) {
        const auto& callee=result.functions[function_index.at(call.callee)].propagated;
        call.may_read=callee.nonlocal_reads; call.may_write=callee.nonlocal_writes;
        call.may_unwind=callee.may_unwind;
    }
    result.body_coverage_complete=result.unavailable_definitions.empty();
    for(const auto& function:result.functions) {
        result.body_coverage_complete&=function.body_coverage_complete;
        result.all_nonlocal_boundaries_present&=function.all_nonlocal_boundaries_present;
    }
    return result;
}
} }
