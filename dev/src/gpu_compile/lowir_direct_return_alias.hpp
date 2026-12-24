#pragma once

#include "gpu_compile/lowir_call_argument_origins.hpp"
#include "gpu_compile/lowir_return_origins.hpp"
#include "lowir/program.h"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

// Observations must belong to the same unchanged Program as the call graph
// and argument facts. Function symbols and all instruction ids are Program-local.
struct LowirFunctionReturnPointerOrigins {
    lowir::SymbolId function = lowir::kNoId;
    std::vector<LowirReturnPointerObservation> returns;
};

enum class DirectReturnAliasKind : std::uint8_t {
    caller_origin,
    global_symbol,
    callee_local_slot,
    null_pointer,
    unknown
};

struct LowirDirectReturnAliasEvidence {
    DirectReturnAliasKind kind = DirectReturnAliasKind::unknown;
    // SymbolId for global_symbol, callee SlotId for callee_local_slot.
    std::uint32_t id = lowir::kNoId;
    // Present only for caller_origin. Its ids belong to the caller.
    PointerOrigin caller_origin{};
    // Preserve the explicit return and parameter that produced this evidence.
    lowir::InstId return_instruction = lowir::kNoId;
    std::uint32_t parameter = lowir::kNoId;
};

struct LowirDirectReturnAlias {
    lowir::SymbolId caller = lowir::kNoId;
    lowir::SymbolId callee = lowir::kNoId;
    lowir::InstId instruction = lowir::kNoId;
    std::vector<LowirDirectReturnAliasEvidence> evidence;
};

// One record per resolved direct definition call. An empty or missing return
// summary contributes unknown. Non-definition calls are omitted and carry no
// alias or safety guarantee. Callee local slots remain scoped to the callee.
std::vector<LowirDirectReturnAlias> project_lowir_direct_return_aliases(
    const LowirCallGraph& graph,
    const LowirCallArgumentOrigins& arguments,
    const std::vector<LowirFunctionReturnPointerOrigins>& returns);

// Convenience entry point using the Program's direct-call graph.
std::vector<LowirDirectReturnAlias> analyze_lowir_direct_return_aliases(
    const lowir::Program& program,
    const LowirCallArgumentOrigins& arguments,
    const std::vector<LowirFunctionReturnPointerOrigins>& returns);

} } // namespace cxc::gpu_compile
