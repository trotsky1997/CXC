#pragma once

#include "stages.hpp"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

struct ReachabilityResult {
    // One byte per node: 1 if reachable from any entry, otherwise 0.
    std::vector<std::uint8_t> reachable;
    std::uint32_t rounds = 0;
};

// The CSR incoming-edge representation has offsets.size() - 1 nodes.
// Every entry must be a valid node index. A node is reachable if it is an
// entry or has a reachable predecessor.
bool valid_reachability_input(
    const std::vector<std::uint32_t>& predecessor_offsets,
    const std::vector<std::uint32_t>& predecessors,
    const std::vector<std::uint32_t>& entries,
    std::uint32_t maximum_rounds, std::string& error);

Outcome<ReachabilityResult> reachability_cpu(
    const std::vector<std::uint32_t>& predecessor_offsets,
    const std::vector<std::uint32_t>& predecessors,
    const std::vector<std::uint32_t>& entries,
    std::uint32_t maximum_rounds);

Outcome<ReachabilityResult> reachability_gpu(
    const std::vector<std::uint32_t>& predecessor_offsets,
    const std::vector<std::uint32_t>& predecessors,
    const std::vector<std::uint32_t>& entries,
    std::uint32_t maximum_rounds);

Outcome<ReachabilityResult> reachability(
    const std::vector<std::uint32_t>& predecessor_offsets,
    const std::vector<std::uint32_t>& predecessors,
    const std::vector<std::uint32_t>& entries,
    Device requested,
    std::uint32_t maximum_rounds);

} } // namespace cxc::gpu_compile
