#pragma once

#include "gpu_compile/lowir_memory_access_ranges.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class LowirSlotOverlap : std::uint8_t { unknown, disjoint, overlap };

// Compare half-open byte ranges relative to the same slot. Unknown facts,
// different slots, zero widths and unrepresentable signed ends yield unknown.
// Known ranges outside the slot can still be compared geometrically.
LowirSlotOverlap classify_lowir_slot_overlap(
    const LowirMemoryAccessRange& first,
    const LowirMemoryAccessRange& second) noexcept;

struct LowirSlotOverlapPair {
    std::uint32_t slot_id = lowir::kNoId;
    lowir::InstId first = lowir::kNoId;
    lowir::InstId second = lowir::kNoId;
    LowirSlotOverlap relation = LowirSlotOverlap::unknown;
};

struct LowirAdjacentSlotOverlaps {
    std::vector<LowirSlotOverlapPair> pairs;
    std::size_t skipped = 0;
    bool truncated = false;
};

// Sort comparable observations by slot and signed offset, preserving input
// order for ties. Compare consecutive observations within each slot only.
// max_pairs bounds materialized results; skipped counts unusable observations.
// This query does not enumerate all overlapping pairs.
LowirAdjacentSlotOverlaps adjacent_lowir_slot_overlaps(
    const std::vector<LowirMemoryAccessRange>& accesses,
    std::size_t max_pairs);

} } // namespace cxc::gpu_compile
