#pragma once

#include "gpu_compile/lowir_call_graph.hpp"
#include "gpu_compile/lowir_call_argument_origins.hpp"
#include "gpu_compile/lowir_constprop.hpp"
#include "lowir/program.h"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

// The function is a symbol in the same Program passed to the analysis.
// Temp ids in facts are local to that function's body.
struct LowirFunctionConstProp {
    lowir::SymbolId function = lowir::kNoId;
    ConstPropResult facts;
};

struct LowirDirectCallConstant {
    lowir::SymbolId caller = lowir::kNoId;
    lowir::SymbolId callee = lowir::kNoId;
    lowir::InstId instruction = lowir::kNoId;
    LowirCallTargetKind target_kind = LowirCallTargetKind::indirect;
    std::uint32_t ordinal = 0;
    lowir::Value argument{};
    lowir::TempId temp = lowir::kNoId;
    ConstFact fact;
    lowir::DebugLocation location{};
};

struct LowirDirectCallConstants {
    std::vector<LowirDirectCallConstant> arguments;
    std::vector<LowirCallArgumentIssue> issues;
};

// Observe actual arguments of direct calls in function-symbol and block order.
// Missing, ambiguous or unsuccessful caller propagation cannot establish a
// constant. Results own their records. Indirect calls are excluded.
LowirDirectCallConstants analyze_lowir_direct_call_constants(
    const lowir::Program& program,
    const std::vector<LowirFunctionConstProp>& caller_facts);

} } // namespace cxc::gpu_compile
