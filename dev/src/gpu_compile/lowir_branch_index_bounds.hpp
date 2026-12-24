#pragma once

#include "lowir_bounded_index_observations.hpp"
#include "lowir_signed_branch_ranges.hpp"
#include "lowir_unsigned_branch_ranges.hpp"

namespace cxc { namespace gpu_compile {

struct LowirBranchIndexBounds {
    LowirIndexRange index;
    lowir::InstId branch = lowir::kNoId;
    lowir::InstId comparison = lowir::kNoId;
    lowir::BlockId destination = lowir::kNoId;
    lowir::TempId subject = lowir::kNoId;
    bool true_edge = false;
    bool contradictory = false;
};

// Classify an inclusive index interval as byte offsets from a local slot.
// Overflow or an invalid interval leaves the classification unknown.
IndexRangeStatus classify_branch_index_bounds(std::int64_t minimum,
    std::int64_t maximum, std::int64_t base_offset, std::uint64_t element_bytes,
    std::uint64_t slot_bytes);

// Only observations whose subject is the Index operand and whose destination
// contains the Index are emitted. Each result applies solely to that incoming
// edge. unsigned_widths is indexed by TempId; zero denotes an unknown width.
std::vector<LowirBranchIndexBounds> lowir_branch_index_bounds(
    const lowir::Program& program, const lowir::FunctionBody& body,
    const LowirSignedRanges& ranges,
    const std::vector<LowirSignedBranchRangeObservation>& signed_edges,
    const std::vector<LowirBranchRangeObservation>& unsigned_edges,
    const std::vector<unsigned>& unsigned_widths);

} }
