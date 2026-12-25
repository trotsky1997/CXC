#pragma once

#include "stages.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace cxc { namespace gpu_compile {

// Each bit is an explicit caller-assigned fact ID in [0, 63]. A set bit means
// that the corresponding variable or loan may be invalid at that program point.
struct StrictNode {
    std::vector<std::uint32_t> predecessors;
    std::uint64_t generate = 0;
    std::uint64_t kill = 0;
    std::uint64_t use_mask = 0;
    std::size_t source_byte_offset = 0;
};

struct StrictDiagnostic {
    std::uint32_t node_index = 0;
    std::size_t source_byte_offset = 0;
    std::uint32_t fact_id = 0;
    // true when the invalid fact was generated or retained at this node;
    // false when it was present on entry and killed by this node's transfer.
    bool invalid_after_transfer = false;
};

struct StrictFactsResult {
    std::vector<std::uint64_t> in_facts;
    std::vector<std::uint64_t> out_facts;
    std::vector<StrictDiagnostic> diagnostics;
    Device used = Device::cpu;
    std::uint32_t rounds = 0;
    std::uint64_t node_visits = 0;
    std::uint64_t edge_visits = 0;
    std::uint64_t schedule_node_steps = 0;
    std::uint64_t schedule_edge_steps = 0;
};

// Solves may-invalid reaching facts with the requested device. Diagnostics are
// emitted in node-index, then ascending fact-ID order. This is a restricted
// dataflow analysis and makes no general C++ safety proof.
Outcome<StrictFactsResult> analyze_strict_facts(
    const std::vector<StrictNode>& nodes,
    Device requested,
    std::uint32_t maximum_rounds);

} } // namespace cxc::gpu_compile
