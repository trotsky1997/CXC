#pragma once

#include "gpu_compile/lowir_local_facts.hpp"
#include <vector>

namespace cxc { namespace gpu_compile {

// Instructions must be in execution order within each block. Each block is
// analyzed independently. No proof crosses a block boundary.
struct LocalStoreBlockOrder {
    lowir::BlockId block = lowir::kNoId;
    std::vector<lowir::InstId> instructions;
};

struct LocalStoreOverwrite {
    lowir::InstId store = lowir::kNoId;
    lowir::InstId overwritten_by = lowir::kNoId;
};

struct LocalStoreLiveness {
    // A missing overwriter means that overwrite could not be proved.
    std::vector<LocalStoreOverwrite> stores;
    // Instructions whose memory effects were not supported by this analysis.
    std::vector<lowir::InstId> unsupported;
};

LocalStoreLiveness observe_local_store_liveness(
    const LowirPointerOrigins& origins, const LocalInstructionFacts& facts,
    const std::vector<LocalStoreBlockOrder>& blocks);

// Collects actual instruction facts from the body. Block order must be
// extracted from this same body, including every instruction in each block.
LocalStoreLiveness observe_local_store_liveness(
    const lowir::Program& program, const lowir::FunctionBody& body,
    const LowirPointerOrigins& origins,
    const std::vector<LocalStoreBlockOrder>& blocks);

} } // namespace cxc::gpu_compile
