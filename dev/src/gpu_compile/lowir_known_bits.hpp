#pragma once

#include "../lowir/program.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

struct LowirKnownBits {
    unsigned width = 0;
    std::uint64_t known_zero = 0;
    std::uint64_t known_one = 0;
};

struct LowirKnownBitsResult {
    std::vector<LowirKnownBits> temps; // Indexed by original TempId.
    std::size_t rounds = 0;
    bool converged = false;
    bool limit_reached = false;
};

// Analyze integer values without changing the body. All phi edges are considered.
// If the round limit is reached, masks are cleared to avoid publishing
// provisional facts. Width zero denotes a noninteger type.
LowirKnownBitsResult lowir_known_bits(const lowir::FunctionBody& body,
                                      std::size_t max_rounds = 64);

} } // namespace cxc::gpu_compile
