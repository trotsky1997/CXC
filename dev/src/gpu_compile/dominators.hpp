#pragma once

#include "reachability.hpp"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

struct DominatorResult {
    static constexpr std::uint32_t kNoImmediateDominator = UINT32_MAX;

    // Row-major owning bit matrix. bit dominators[node * words_per_row +
    // candidate / 64] is set when candidate dominates node. Each reachable
    // node also dominates itself; unreachable nodes contain only their own bit.
    std::vector<std::uint64_t> dominator_bits;
    std::uint32_t words_per_row = 0;
    // Sorted candidate indices represented by each matrix row.
    std::vector<std::vector<std::uint32_t>> dominators;
    // Root and unreachable nodes have no immediate dominator.
    std::vector<std::uint32_t> immediate_dominator;
    std::vector<std::uint8_t> reachable;
    std::uint32_t rounds = 0;
};

constexpr std::uint32_t kMaximumDominatorNodes = 256;
constexpr std::uint32_t kMaximumDominatorRounds = 256;

// Input uses the same incoming-edge CSR representation as reachability.
// Dominance is rooted at the single entry in entries. The result is bounded
// to kMaximumDominatorNodes and kMaximumDominatorRounds.
Outcome<DominatorResult> dominators(
    const std::vector<std::uint32_t>& predecessor_offsets,
    const std::vector<std::uint32_t>& predecessors,
    const std::vector<std::uint32_t>& entries,
    Device requested);

} } // namespace cxc::gpu_compile
