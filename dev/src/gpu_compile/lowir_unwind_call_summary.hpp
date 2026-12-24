#pragma once

#include "lowir_interprocedural_effects.hpp"
#include "native_strict_exception_flow.hpp"
#include "lowir_cleanup_exit_paths.hpp"

#include <vector>

namespace cxc { namespace gpu_compile {

// A declaration supplied by the producer of the native exception facts.
// Unknown includes absent and unsupported declarations.
enum class LowirUnwindBoundary { unknown, may_unwind, noexcept_boundary };

struct LowirUnwindDeclaration {
    lowir::SymbolId callee = lowir::kNoId;
    LowirUnwindBoundary boundary = LowirUnwindBoundary::unknown;
};

// One entry per caller whose native exception facts were collected.
struct LowirLocalUnwindFacts {
    lowir::SymbolId caller = lowir::kNoId;
    NativeExceptionFlowSummary flow;
    CleanupExitPaths exits;
};

struct LowirUnwindHandlerProjection {
    NativeExceptionPath path;
    std::vector<CleanupExitObservation> exits;
};

struct LowirUnwindCallSite {
    LowirCallEdge edge;
    LowirUnwindBoundary boundary = LowirUnwindBoundary::unknown;
    bool conflicting_declarations = false;
    // Coverage is copied from the interprocedural analysis when available.
    bool has_effect_coverage = false;
    LowirEffectCallCoverage effects;
    // A noexcept declaration does not erase explicit local EH evidence.
    bool has_local_facts = false;
    bool local_exits_truncated = false;
    std::vector<NativeExceptionFlowIssue> local_issues;
    std::vector<LowirUnwindHandlerProjection> handlers;
};

struct LowirUnwindCallSummary {
    // Owns all rows and their nested observations. IDs remain Program-local.
    // Includes direct unresolved and external sites with their original IDs.
    std::vector<LowirUnwindCallSite> calls;
};

// Inputs must describe the same unmodified Program. Indirect calls are excluded.
// Declarations are keyed by callee identity. No declaration is inferred from
// effect coverage, target availability, or the absence of local EH edges.
// Local facts describe structural reachability, including actual cleanup paths.
LowirUnwindCallSummary summarize_lowir_unwind_calls(
    const LowirCallGraph& graph,
    const LowirInterproceduralEffects& effects,
    const std::vector<LowirUnwindDeclaration>& declarations,
    const std::vector<LowirLocalUnwindFacts>& local_facts);

}} // namespace cxc::gpu_compile
