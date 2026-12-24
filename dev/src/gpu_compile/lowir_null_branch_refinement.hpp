#pragma once

#include "lowir/program.h"
#include "gpu_compile/lowir_pointer_nullness.hpp"

#include <vector>

namespace cxc { namespace gpu_compile {

// One observation per branch edge. Unknown is also used for unsupported
// comparisons and conditions. Edge identity is preserved even when both
// destinations are the same block.
struct LowirNullBranchEdge {
    lowir::InstId branch = lowir::kNoId;
    lowir::InstId compare = lowir::kNoId;
    lowir::BlockId source = lowir::kNoId;
    lowir::BlockId destination = lowir::kNoId;
    lowir::TempId condition = lowir::kNoId;
    lowir::TempId pointer = lowir::kNoId;
    bool true_edge = false;
    PointerNullness state = PointerNullness::unknown;
};

// Advisory edge facts only. Does not modify the body or its acceptance rules.
// A fact applies to this edge, not to every predecessor of its destination.
std::vector<LowirNullBranchEdge> lowir_null_branch_refinements(
    const lowir::FunctionBody& body);

} } // namespace cxc::gpu_compile
