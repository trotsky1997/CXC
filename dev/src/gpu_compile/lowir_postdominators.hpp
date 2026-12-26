#pragma once

#include "lowir_cfg.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Whether a block is reachable from the CFG entry and whether it can reach a
// statically known exit. A reachable block that cannot reach an exit is
// classified as nonterminating, even if it has outgoing edges to other
// nonterminating blocks.
enum class LowirPostDominatorStatus : std::uint8_t {
    Unreachable = 0,
    Nonterminating = 1,
    CanReachExit = 2
};

struct LowirPostDominatorResult {
    static constexpr std::uint32_t kNoImmediatePostDominator = UINT32_MAX;

    bool ok = true;
    std::string diagnostic;

    // The virtual exit has dense index virtual_exit and is the final row in
    // the matrix. Real block indices retain LowirCfg dense layout order.
    std::uint32_t virtual_exit = LowirCfg::kNoDenseBlock;
    std::uint32_t words_per_row = 0;
    // Row-major owning bit matrix. For a real block that can reach an exit,
    // bit p is set exactly when p postdominates that block. Unreachable and
    // nonterminating blocks contain only their own bit. The virtual exit row
    // contains only the virtual exit bit.
    std::vector<std::uint64_t> post_dominator_bits;
    // Sorted dense indices (including virtual_exit where applicable).
    std::vector<std::vector<std::uint32_t>> post_dominators;
    // Dense indices of immediate postdominators. The virtual exit is a valid
    // result for real blocks; the virtual exit itself has no immediate node.
    std::vector<std::uint32_t> immediate_post_dominator;
    std::vector<LowirPostDominatorStatus> status;
    std::uint32_t rounds = 0;
    // Actual bounded FIFO/edge construction observations for this analysis.
    // Counts refer to the two mark-before-enqueue traversals, not graph size
    // estimates; capacity is the single reused underlying vector storage.
    std::size_t unique_successor_edges = 0;
    std::size_t forward_enqueued = 0, forward_read = 0;
    std::size_t reverse_enqueued = 0, reverse_read = 0;
    std::size_t work_capacity = 0, forward_capacity = 0, reverse_capacity = 0;
};

// Computes postdominators over the statically known CFG represented by
// incoming-edge CSR. All real blocks that can reach a real exit (a block with
// no successors) are analyzed against one virtual exit connected from every
// real exit. Unreachable and reachable nonterminating blocks are reported in
// status and receive singleton postdominator sets. The CFG is not mutated.
LowirPostDominatorResult lowir_postdominators(const LowirCfg& cfg);

} } // namespace cxc::gpu_compile
