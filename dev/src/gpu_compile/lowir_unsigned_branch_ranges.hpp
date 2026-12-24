#pragma once

#include "lowir_value_interval.hpp"
#include "lowir_cfg.hpp"

namespace cxc { namespace gpu_compile {

enum class UnsignedRelation { less, less_equal, greater, greater_equal, equal, not_equal };
enum class UnsignedRangeState { unknown, range, contradictory };

struct UnsignedEdgeRange {
    UnsignedRangeState state = UnsignedRangeState::unknown;
    LowirValueInterval interval;
};

// Refines the left operand against a literal. Both edges remain represented.
// An unknown input interval denotes the entire unsigned domain of width.
UnsignedEdgeRange refine_unsigned_edge(UnsignedRelation relation,
    std::uint64_t literal, unsigned width, const LowirValueInterval& input,
    bool true_edge);


struct LowirBranchRangeObservation {
    lowir::InstId branch = lowir::kNoId;
    lowir::InstId comparison = lowir::kNoId;
    lowir::BlockId destination = lowir::kNoId;
    lowir::TempId subject = lowir::kNoId;
    bool true_edge = false;
    UnsignedRelation relation = UnsignedRelation::equal;
    std::uint64_t literal = 0;
    UnsignedEdgeRange result;
};

// Adapts actual Branch -> Compare LowIR definitions to the primitive above.
std::vector<LowirBranchRangeObservation> lowir_unsigned_branch_ranges(
    const lowir::FunctionBody& body, const ConstPropResult& constants,
    const LowirValueIntervals& intervals);

} }
