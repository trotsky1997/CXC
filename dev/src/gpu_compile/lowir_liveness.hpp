#pragma once

#include "../lowir/program.h"
#include "stages.hpp"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

struct LowirLiveness {
    // All rows follow the placed-block order in FunctionBody::layout.
    std::vector<lowir::BlockId> block_ids;
    std::vector<std::vector<lowir::TempId>> live_in;
    std::vector<std::vector<lowir::TempId>> live_out;
    // Maximum number of solver rounds across the 64-bit slices.
    std::uint32_t rounds = 0;
};

// Each solver word represents up to 64 original temporary IDs. At most
// 4096 temporaries (64 slices) are supported. max_rounds applies per slice.
// On success, live sets are sorted and contain original LowIR IDs. Phi inputs
// are live on their corresponding incoming edges. Phi results are definitions
// in the destination block. Outcome::used reports the device used by solve_flow.
Outcome<LowirLiveness> analyze_lowir_liveness(const lowir::FunctionBody& body,
                                            Device requested,
                                            std::uint32_t max_rounds);

} } // namespace cxc::gpu_compile
