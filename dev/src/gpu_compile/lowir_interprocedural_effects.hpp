#pragma once
#include "lowir_call_graph.hpp"
#include "lowir_effect_summary.hpp"
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// These are conservative structural may-effects. Local accesses remain owned
// by the function that contains them; they do not become caller stack accesses.
struct LowirEffectDomain {
    bool local_reads=false,local_writes=false;
    bool nonlocal_reads=false,nonlocal_writes=false;
    bool calls=false,may_unwind=false,atomics=false;
    bool explicit_throw=false,explicit_resume=false,declared_noreturn_call=false;
};
struct LowirFunctionEffectInput {
    lowir::SymbolId symbol=lowir::kNoId;
    bool available=true;
    LowirEffectSummary local;
    std::vector<LocalCallEffect> calls;
    std::vector<LocalExceptionSite> exceptions;
};
struct LowirEffectCallCoverage {
    lowir::SymbolId caller=lowir::kNoId,callee=lowir::kNoId;
    lowir::InstId instruction=lowir::kNoId;
    LowirCallTargetKind target_kind=LowirCallTargetKind::indirect;
    bool boundary_present=false,uses_local_summary=false;
    bool unavailable_definition=false;
    bool may_read=true,may_write=true,may_unwind=true,declared_noreturn=false;
    lowir::DebugLocation location{};
    std::string source_file;
};
struct LowirInterproceduralFunctionEffects {
    lowir::SymbolId symbol=lowir::kNoId;
    std::size_t component=static_cast<std::size_t>(-1);
    bool local_summary_available=false,recursive=false,reaches_recursion=false;
    bool body_coverage_complete=true,all_nonlocal_boundaries_present=true;
    LowirEffectSummary local;
    LowirEffectDomain intrinsic,propagated;
    // Unique Program-local definition IDs, including this function and all
    // members of a reachable recursive SCC. This is not an invocation count.
    std::vector<lowir::SymbolId> reachable_definitions;
    // Indices into the owning result.calls list. Includes only call sites whose
    // target body/local summary could not be consumed.
    std::vector<std::size_t> uncovered_calls;
};
struct LowirInterproceduralEffects {
    bool body_coverage_complete=true,all_nonlocal_boundaries_present=true;
    std::vector<lowir::SymbolId> unavailable_definitions;
    std::vector<LowirInterproceduralFunctionEffects> functions;
    std::vector<LowirEffectCallCoverage> calls;
};

// Uses the existing direct-call graph/SCC identities and local facts from this
// unmodified Program. No linking-name or cross-TU identity is manufactured.
// Recursive propagation is an SCC reachability/finite boolean join, not a sum
// of call counts. External and indirect bodies remain explicit coverage gaps.
LowirInterproceduralEffects analyze_lowir_interprocedural_effects(
    const lowir::Program&,const LowirCallGraph&,
    const std::vector<LowirFunctionEffectInput>&);
} }
