#pragma once

#include "gpu_compile/lowir_facts.hpp"
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

struct NativeStrictLocalDiagnostic {
    std::string code;
    std::string function_name;
    std::string source_file;
    lowir::DebugLocation location{};
    lowir::InstId instruction = lowir::kNoId;
    std::string reason;
};

struct NativeStrictLocalCoverage {
    std::string area;
    std::string reason;
};

struct NativeStrictLocalResult {
    std::vector<NativeStrictLocalDiagnostic> diagnostics;
    std::vector<NativeStrictLocalCoverage> unsupported;
    // This policy covers only a subset of native Strict obligations.
    bool full_strict = false;
    bool has_diagnostics() const { return !diagnostics.empty(); }
};

// Opt-in, read-only consumer of owning facts from analyze_lowir_facts.
// Diagnostics describe proven local observations. An empty result does not
// establish safety. Unsupported coverage must be surfaced by the caller.
NativeStrictLocalResult evaluate_native_strict_local(const LowirFacts& facts);

} } // namespace cxc::gpu_compile
