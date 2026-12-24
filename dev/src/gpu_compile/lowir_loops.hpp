#pragma once

#include "dominators.hpp"
#include "lowir_cfg.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// A statically known CFG edge. Node indices are dense CFG indices, matching
// LowirCfg::block_ids and DominatorResult rows.
struct LowirLoopEdge {
    std::uint32_t from = LowirCfg::kNoDenseBlock;
    std::uint32_t to = LowirCfg::kNoDenseBlock;
};

struct LowirNaturalLoop {
    std::uint32_t header = LowirCfg::kNoDenseBlock;
    std::vector<std::uint32_t> latches;
    // Sorted dense node indices, including the header.
    std::vector<std::uint32_t> members;
    std::vector<LowirLoopEdge> exits;
    // Index in LowirLoopForest::loops, or kNoParent for a top-level loop.
    std::uint32_t parent = UINT32_MAX;
    // Direct children, sorted by header dense index.
    std::vector<std::uint32_t> children;
};

struct LowirIrreducibleRegion {
    // Strongly connected component nodes, sorted by dense index.
    std::vector<std::uint32_t> members;
    // Nodes in the component with incoming edges from outside it (plus entry
    // when the CFG entry is in the component), sorted and unique.
    std::vector<std::uint32_t> entries;
};

struct LowirLoopForest {
    bool ok = true;
    std::string diagnostic;
    // Loops are ordered by header dense index. Multiple latches for one header
    // form one natural loop.
    std::vector<LowirNaturalLoop> loops;
    std::vector<LowirIrreducibleRegion> irreducible_regions;
};

// Builds natural loops from actual incoming-edge CSR and the supplied
// dominator result. A backedge u -> h is an edge where h dominates u. Invalid
// or inconsistent input is reported in ok/diagnostic. Unreachable CFG nodes
// do not contribute loops. Irreducible cyclic SCCs are reported explicitly;
// natural loops that can still be established from dominating backedges are
// retained alongside that diagnosis.
LowirLoopForest lowir_loops(const LowirCfg& cfg,
                            const DominatorResult& dominance);

} } // namespace cxc::gpu_compile
