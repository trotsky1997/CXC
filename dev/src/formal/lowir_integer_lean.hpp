#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "lowir/program.h"

namespace cxc { namespace formal {

struct LowirIntegerLeanDiagnostic
{
    lowir::SymbolId symbol = lowir::kNoId;
    lowir::InstId instruction = lowir::kNoId;
    lowir::DebugLocation location{};
    std::string reason;
};

struct LowirIntegerLeanResult
{
    bool complete = true;
    std::uint32_t functions_seen = 0;
    std::uint32_t functions_emitted = 0;
    std::uint32_t instructions_emitted = 0;
    std::string source;
    std::vector<LowirIntegerLeanDiagnostic> diagnostics;
};

// Emits definitions for supported, bounded straight-line LowIR integer
// functions. This describes LowIR bit-vector operations only; it makes no
// theorem claim about equivalence to ISO C or C++ execution.
LowirIntegerLeanResult emit_lowir_integer_lean(const lowir::Program& program);

} } // namespace cxc::formal
