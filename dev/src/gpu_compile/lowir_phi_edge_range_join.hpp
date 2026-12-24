#pragma once

#include "lowir_signed_branch_ranges.hpp"
#include "lowir_unsigned_branch_ranges.hpp"

#include <vector>

namespace cxc { namespace gpu_compile {

// One incoming operand of a Phi. A non-temporary operand has source == kNoId.
struct LowirPhiRangeIncoming {
    lowir::InstId phi = lowir::kNoId;
    lowir::BlockId predecessor = lowir::kNoId;
    lowir::BlockId destination = lowir::kNoId;
    lowir::TempId temporary = lowir::kNoId;
    lowir::TempId source = lowir::kNoId;
};

// Actual CFG branch arm. Supply this only for an established edge.
struct LowirPhiRangeBranchEdge {
    lowir::InstId branch = lowir::kNoId;
    lowir::BlockId predecessor = lowir::kNoId;
    lowir::BlockId destination = lowir::kNoId;
    bool true_edge = false;
};

struct LowirPhiEdgeRangeProjection {
    LowirPhiRangeIncoming incoming;
    lowir::InstId branch = lowir::kNoId;
    bool true_edge = false;
    SignedEdgeRange signed_range;
    UnsignedEdgeRange unsigned_range;
};

// Project each incoming value independently. Branch facts are applicable only
// when the actual predecessor, destination, branch arm and subject match.
// Missing or ambiguous edge information leaves the global value range intact.
// A contradictory edge is retained explicitly in the corresponding domain.
std::vector<LowirPhiEdgeRangeProjection> lowir_phi_edge_range_join(
    const std::vector<LowirPhiRangeIncoming>& incoming,
    const std::vector<LowirPhiRangeBranchEdge>& edges,
    const LowirSignedRanges& signed_ranges,
    const LowirValueIntervals& unsigned_ranges,
    const std::vector<LowirSignedBranchRangeObservation>& signed_facts,
    const std::vector<LowirBranchRangeObservation>& unsigned_facts);

} } // namespace cxc::gpu_compile
