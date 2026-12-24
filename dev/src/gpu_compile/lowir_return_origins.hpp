#pragma once

#include "gpu_compile/lowir_pointer_origins.hpp"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class ReturnPointerOriginKind : std::uint8_t {
    local_slot, parameter_temp, global_symbol, null_pointer, unknown
};

struct LowirReturnPointerEvidence {
    ReturnPointerOriginKind kind = ReturnPointerOriginKind::unknown;
    // SlotId, original parameter index, or SymbolId according to kind.
    // Null and unknown use kNoId.
    std::uint32_t id = lowir::kNoId;
};

struct LowirReturnPointerObservation {
    lowir::InstId instruction = lowir::kNoId;
    lowir::BlockId block = lowir::kNoId;
    lowir::TempId value_temp = lowir::kNoId;
    lowir::DebugLocation location{};
    std::vector<LowirReturnPointerEvidence> evidence;
};

// Observes explicit returns of pointer temporaries in the supplied body.
// The origin rows must come from the same, unchanged body. Parameter identity
// is established by the LowIR parameter prefix. Other evidence comes directly
// from the supplied origin row. Missing or incomplete rows contribute unknown.
// No names, aliases, or interprocedural relationships are inferred.
std::vector<LowirReturnPointerObservation> lowir_return_pointer_origins(
    const lowir::FunctionBody& body, const LowirPointerOrigins& origins);

} } // namespace cxc::gpu_compile
