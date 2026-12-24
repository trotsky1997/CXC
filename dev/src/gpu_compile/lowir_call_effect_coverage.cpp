#include "lowir_call_effect_coverage.hpp"

#include <unordered_map>

namespace cxc { namespace gpu_compile {

const LowirCallEffectProjection* LowirCallEffectCoverage::find(
    lowir::SymbolId caller, lowir::InstId instruction) const {
    const LowirCallEffectProjection* result = nullptr;
    for (const auto& call : calls) {
        if (call.coverage.caller != caller ||
            call.coverage.instruction != instruction) continue;
        if (result) return nullptr;
        result = &call;
    }
    return result;
}

LowirCallEffectCoverage project_lowir_call_effect_coverage(
    const LowirInterproceduralEffects& effects) {
    // Duplicate identities cannot safely select a function summary.
    std::unordered_map<lowir::SymbolId,
                       const LowirInterproceduralFunctionEffects*> functions;
    for (const auto& function : effects.functions) {
        if (function.symbol == lowir::kNoId) continue;
        const auto inserted = functions.emplace(function.symbol, &function);
        if (!inserted.second) inserted.first->second = nullptr;
    }

    LowirCallEffectCoverage result;
    result.calls.reserve(effects.calls.size());
    for (const auto& site : effects.calls) {
        LowirCallEffectProjection call;
        call.coverage = site;
        if (site.target_kind == LowirCallTargetKind::defined_function &&
            site.uses_local_summary && !site.unavailable_definition &&
            site.callee != lowir::kNoId) {
            const auto it = functions.find(site.callee);
            if (it != functions.end() && it->second &&
                it->second->local_summary_available) {
                const auto& function = *it->second;
                call.uses_propagated_effects = true;
                call.body_coverage_complete = function.body_coverage_complete;
                call.all_nonlocal_boundaries_present =
                    function.all_nonlocal_boundaries_present;
                const bool incomplete=!call.body_coverage_complete || !call.all_nonlocal_boundaries_present;
                call.may_read = incomplete || function.propagated.nonlocal_reads;
                call.may_write = incomplete || function.propagated.nonlocal_writes;
                call.may_unwind = incomplete || function.propagated.may_unwind ||
                    function.propagated.explicit_throw ||
                    function.propagated.explicit_resume;
            }
        }
        if (!call.uses_propagated_effects) {
            // Preserve explicit boundary facts when supplied. Unknown boundaries
            // and missing defined summaries retain conservative may-effects.
            if (site.target_kind != LowirCallTargetKind::defined_function &&
                site.boundary_present) {
                call.may_read = site.may_read;
                call.may_write = site.may_write;
                call.may_unwind = site.may_unwind;
                call.all_nonlocal_boundaries_present = true;
            }
        }
        result.calls.push_back(call);
    }
    return result;
}

} }
