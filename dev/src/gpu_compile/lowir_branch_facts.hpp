#pragma once

#include "lowir_constprop.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

struct LowirBranchFact {
    lowir::InstId instruction = lowir::kNoId;
    std::uint32_t location = lowir::kNoId;
    lowir::BlockId taken = lowir::kNoId;
    lowir::BlockId untaken = lowir::kNoId;
};

struct LowirBranchFactsResult {
    std::vector<LowirBranchFact> branches;
    std::string error;
    explicit operator bool() const noexcept { return error.empty(); }
};

// Reports branches whose condition is known from ConstPropResult. A nonzero
// condition selects ops[1]; zero selects ops[2]. Unknown or unsupported
// conditions produce no branch fact.
LowirBranchFactsResult lowir_branch_facts(const lowir::FunctionBody& body,
                                          const ConstPropResult& constants);

} } // namespace cxc::gpu_compile
