#pragma once

#include "gpu_compile/lowir_call_graph.hpp"
#include "gpu_compile/lowir_pointer_origins.hpp"
#include "lowir/program.h"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

// Pointer facts are scoped to the original function symbol. Temp ids are
// local to that function. The caller owns the input facts.
struct LowirFunctionPointerOrigins {
    lowir::SymbolId function = lowir::kNoId;
    LowirPointerOrigins facts;
};

enum class CallArgumentOriginKind : std::uint8_t {
    non_pointer,
    pointer_temp,
    unknown,
    unsupported,
    pointer_global
};

struct LowirCallArgumentOrigin {
    lowir::SymbolId caller = lowir::kNoId;
    lowir::SymbolId callee = lowir::kNoId;
    lowir::InstId instruction = lowir::kNoId;
    LowirCallTargetKind target_kind = LowirCallTargetKind::indirect;
    std::uint32_t ordinal = 0; // Zero-based index in the actual argument list.
    lowir::Value argument{};
    lowir::TempId temp = lowir::kNoId;
    CallArgumentOriginKind kind = CallArgumentOriginKind::unknown;
    bool unknown = true; // May be true alongside known origins.
    std::vector<PointerOrigin> origins;
    lowir::DebugLocation location{};
};

enum class CallArgumentShapeIssue : std::uint8_t {
    missing_signature,
    invalid_operand_range,
    argument_count_mismatch
};

struct LowirCallArgumentIssue {
    lowir::SymbolId caller = lowir::kNoId;
    lowir::SymbolId callee = lowir::kNoId;
    lowir::InstId instruction = lowir::kNoId;
    CallArgumentShapeIssue issue = CallArgumentShapeIssue::missing_signature;
    lowir::DebugLocation location{};
};

struct LowirCallArgumentOrigins {
    std::vector<LowirCallArgumentOrigin> arguments;
    std::vector<LowirCallArgumentIssue> issues;
};

// Advisory facts. Results own their records and origin lists. Calls are
// visited in function-symbol order and block layout order. Missing facts,
// including facts for indirect callees, never imply a known origin.
LowirCallArgumentOrigins analyze_lowir_call_argument_origins(
    const lowir::Program& program,
    const std::vector<LowirFunctionPointerOrigins>& pointer_facts);

} } // namespace cxc::gpu_compile
