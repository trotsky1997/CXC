#pragma once

#include "lowir_signed_range.hpp"

#include <cstdint>
#include <vector>

namespace cxc { namespace gpu_compile {

enum class SignedRelation { less, less_equal, greater, greater_equal, equal, not_equal };
enum class SignedRangeState { unknown, range, contradictory };

struct SignedEdgeRange {
    SignedRangeState state = SignedRangeState::unknown;
    SignedRange interval;
};

// Interpret the input at the specified signed width. An unknown input denotes
// the full signed domain. A single interval cannot represent an interior hole.
SignedEdgeRange refine_signed_edge(SignedRelation relation, std::int64_t literal,
    unsigned width, const SignedRange& input, bool true_edge);

struct LowirSignedBranchRangeObservation {
    lowir::InstId branch = lowir::kNoId;
    lowir::InstId comparison = lowir::kNoId;
    lowir::BlockId destination = lowir::kNoId;
    lowir::TempId subject = lowir::kNoId;
    bool true_edge = false;
    SignedRelation relation = SignedRelation::equal;
    std::int64_t literal = 0;
    SignedEdgeRange result;
};

// Observe each valid destination independently. Relations are expressed with
// the subject on the left, including when the source comparison is reversed.
std::vector<LowirSignedBranchRangeObservation> lowir_signed_branch_ranges(
    const lowir::FunctionBody& body, const ConstPropResult& constants,
    const LowirSignedRanges& ranges);

} }
