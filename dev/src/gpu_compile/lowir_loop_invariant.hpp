#pragma once

#include "lowir_loops.hpp"
#include "lowir/program.h"

#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Facts are owned by the result and remain valid as IDs while the body and
// CFG retain their numbering. Entries correspond to forest.loops in order.
struct LowirLoopInvariantFact {
    std::uint32_t header = LowirCfg::kNoDenseBlock;
    // Instructions in discovery order. A dependency precedes its users.
    std::vector<lowir::InstId> instructions;
    // Subset whose operands are integer literals or results of other
    // constant-dependent instructions. This does not evaluate constants.
    std::vector<lowir::InstId> constant_instructions;
};

struct LowirLoopInvariantResult {
    bool ok = true;
    std::string diagnostic;
    std::vector<LowirLoopInvariantFact> loops;
};

// Identifies invariant integer binary instructions using temporary definitions.
// Literal operands and parameters are invariant. Loads, calls, phis and other
// operations are conservatively excluded. Invariance does not prove that an
// instruction can safely execute on a path where it did not originally run.
// The body, CFG and forest must describe the same function. No IR is modified.
LowirLoopInvariantResult lowir_loop_invariants(const lowir::FunctionBody& body,
                                              const LowirCfg& cfg,
                                              const LowirLoopForest& forest);

} } // namespace cxc::gpu_compile
