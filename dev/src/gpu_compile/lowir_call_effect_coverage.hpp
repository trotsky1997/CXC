#pragma once

#include "lowir_interprocedural_effects.hpp"
#include <vector>

namespace cxc { namespace gpu_compile {

// Effects visible at a call site. Callee-local accesses are excluded.
// The coverage record retains the original target and boundary information.
struct LowirCallEffectProjection {
    LowirEffectCallCoverage coverage;
    bool uses_propagated_effects = false;
    bool body_coverage_complete = false;
    bool all_nonlocal_boundaries_present = false;
    bool may_read = true;
    bool may_write = true;
    bool may_unwind = true;
};

struct LowirCallEffectCoverage {
    std::vector<LowirCallEffectProjection> calls;
    // Returns nullptr when the caller/instruction pair is absent or ambiguous.
    const LowirCallEffectProjection* find(lowir::SymbolId caller,
                                         lowir::InstId instruction) const;
};

// Projects the supplied analysis without resolving targets or recomputing effects.
// The caller must supply effects from the same Program as the call graph.
LowirCallEffectCoverage project_lowir_call_effect_coverage(
    const LowirInterproceduralEffects& effects);

} }
