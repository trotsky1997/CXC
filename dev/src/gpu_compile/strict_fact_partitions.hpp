#pragma once

#include "strict_facts.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

// Owning sparse form of a strict-fact node. Fact IDs are caller-assigned
// numeric identities and are not limited to 64. Repeated IDs in a list have
// set semantics. Generation and kill lists must be disjoint.
struct StrictFactPartitionNode {
    std::vector<std::uint32_t> predecessors;
    std::vector<std::uint32_t> generate;
    std::vector<std::uint32_t> kill;
    std::vector<std::uint32_t> use;
    std::size_t source_byte_offset = 0;
};

struct StrictFactPartitionDiagnostic {
    std::uint32_t node_index = 0;
    std::size_t source_byte_offset = 0;
    // Original caller-assigned fact identity, not a partition-local bit.
    std::uint32_t fact_id = 0;
    // True when invalid after this node's transfer; false when the fact was
    // present on entry and killed at this node.
    bool invalid_after_transfer = false;
};

struct StrictFactPartitionsResult {
    // Sorted, duplicate-free original fact identities at each node.
    std::vector<std::vector<std::uint32_t>> in_facts;
    std::vector<std::vector<std::uint32_t>> out_facts;
    // Ordered by node index, then ascending original fact ID.
    std::vector<StrictFactPartitionDiagnostic> diagnostics;
    Device used = Device::cpu;
    // Sum of rounds reported by all non-empty 64-bit partitions.
    std::uint32_t rounds = 0;
};

// Analyze arbitrary sparse numeric fact identities by grouping IDs into
// numeric bands [64*k, 64*k+63], invoking analyze_strict_facts once per
// occupied band, then merging the local bit results back to original IDs.
// The caller retains ownership of nodes; this function also copies all output
// identity lists. Solver/device errors are returned without manufacturing any
// proof or partial successful result.
Outcome<StrictFactPartitionsResult> analyze_strict_fact_partitions(
    const std::vector<StrictFactPartitionNode>& nodes,
    Device requested,
    std::uint32_t maximum_rounds);

} } // namespace cxc::gpu_compile
