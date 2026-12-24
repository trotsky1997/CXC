#pragma once

#include "lowir_branch_facts.hpp"
#include "lowir_cfg.hpp"
#include "reachability.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// One record per distinct original CFG edge. Block ids and source instruction
// and location are in the original LowIR coordinate system. Location 0 means
// no debug location, as in lowir::Instruction::location.
struct LowirFeasibleEdge {
    lowir::BlockId from = lowir::kNoId;
    lowir::BlockId to = lowir::kNoId;
    lowir::InstId instruction = lowir::kNoId;
    std::uint32_t location = 0;
    bool eliminated = false;
};

struct LowirFeasibleCfgResult {
    LowirCfg cfg;
    LowirBranchFactsResult facts;
    ReachabilityResult reachability;
    Device used = Device::cpu;
    std::vector<LowirFeasibleEdge> edges;
    std::string error;
    explicit operator bool() const noexcept { return error.empty(); }
};

// Requires a successful, converged constant propagation result for this body.
// Only Branch edges explicitly disproven by lowir_branch_facts are removed.
// Switches, jumps and branches without facts retain every distinct edge.
// Reachability is indexed by cfg's dense ids. No LowIR is modified.
LowirFeasibleCfgResult lowir_feasible_cfg(
    const lowir::FunctionBody& body, const ConstPropResult& constants,
    Device requested, std::uint32_t maximum_rounds);

} } // namespace cxc::gpu_compile
