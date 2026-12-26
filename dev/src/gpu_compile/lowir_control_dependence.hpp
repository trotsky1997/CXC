#pragma once

#include "lowir_cfg.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// All node indices in this result are dense indices into LowirCfg::block_ids.
// The virtual exit used during postdominator computation has no BlockId.
struct LowirControlDependenceEdge {
    std::uint32_t controller = LowirCfg::kNoDenseBlock;
    std::uint32_t successor = LowirCfg::kNoDenseBlock;
    std::uint32_t dependent = LowirCfg::kNoDenseBlock;
};

struct LowirControlDependence {
    static constexpr std::uint32_t kVirtualExit = UINT32_MAX;

    bool ok = true;
    std::string diagnostic;

    // Sorted real-node postdominators, including the node itself. The
    // virtual exit is omitted from these lists.
    std::vector<std::vector<std::uint32_t>> postdominators;
    // kVirtualExit means the immediate postdominator is the virtual exit.
    std::vector<std::uint32_t> immediate_postdominator;

    // One record per (controller, successor, dependent) triple, sorted
    // lexicographically. Only real CFG edges are reported.
    std::vector<LowirControlDependenceEdge> edges;
    // Sorted unique node indices, indexed by controller or dependent.
    std::vector<std::vector<std::uint32_t>> dependents;
    std::vector<std::vector<std::uint32_t>> controllers;

    // Nodes that cannot reach any real exit in the supplied CFG.
    std::vector<std::uint8_t> cannot_reach_exit;
    // Actual bounded reverse reachability FIFO observations. All placed
    // nodes (even entry-unreachable) are eligible; no estimated counts.
    std::size_t reverse_enqueued = 0, reverse_read = 0;
    std::size_t work_capacity = 0, reverse_capacity = 0;
};

// Computes postdominance and control dependence over every placed CFG node,
// including nodes unreachable from the entry. A real exit has no successors.
// Each node unable to reach a real exit receives a synthetic edge to the
// virtual exit. Real exits also connect to the virtual exit. This convention
// gives every node a defined postdominator tree even in nonterminating regions.
// Nodes that can reach an exit use ordinary exit-reaching postdominance.
// Synthetic edges affect postdominance but are never reported as CFG edges.
// Invalid incoming-edge CSR or inconsistent block mappings set ok to false.
LowirControlDependence lowir_control_dependence(const LowirCfg& cfg);

} } // namespace cxc::gpu_compile
