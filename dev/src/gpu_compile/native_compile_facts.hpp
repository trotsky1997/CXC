#pragma once
#include "stages.hpp"
#include "lowir/program.h"
#include <cstddef>
#include "support/dump_output_fwd.h"
#include <string>

namespace cxc { namespace gpu_compile {
// Materialize the same owning advisory facts consumed by cxc-gpu-stage and
// CXLINT directly from the native compiler's pre-optimization LowIR.
bool emit_native_compile_facts(cxc::support::DumpOutput& output, const lowir::Program& program,
    Device requested, const std::string& input);
struct NativeLiteralFoldRun {
    // rewritten/skipped retain their literal-fold meanings. Batch counters
    // include folding, use-def, constant propagation and feasible CFG dispatch.
    std::size_t functions=0, rewritten=0, skipped=0, gpu_batches=0, cpu_batches=0, fallbacks=0;
    std::size_t dead_values_removed=0, dead_values_skipped=0;
    std::size_t known_branches_rewritten=0, known_branches_skipped=0, branch_limits=0;
    std::string error;
};
NativeLiteralFoldRun fold_native_program_literals(lowir::Program& program,Device requested);
bool same_compile_facts_path(const std::string& first, const std::string& second);
} }
