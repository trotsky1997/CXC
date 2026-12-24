#include "gpu_compile/lowir_branch_index_bounds.hpp"
#include <cassert>
#include <cstdint>

using namespace cxc::gpu_compile;

int main() {
    using S = IndexRangeStatus;
    assert(classify_branch_index_bounds(0, 4, 0, 4, 16) == S::within_or_one_past);
    assert(classify_branch_index_bounds(4, 4, 0, 4, 16) == S::within_or_one_past);
    assert(classify_branch_index_bounds(5, 8, 0, 4, 16) == S::outside);
    assert(classify_branch_index_bounds(-3, -1, 0, 4, 16) == S::outside);
    assert(classify_branch_index_bounds(-1, 0, 0, 4, 16) == S::may_outside);
    assert(classify_branch_index_bounds(4, 5, 0, 4, 16) == S::may_outside);
    assert(classify_branch_index_bounds(-1, 1, 4, 4, 8) == S::within_or_one_past);
    assert(classify_branch_index_bounds(2, 1, 0, 4, 16) == S::unknown);
    assert(classify_branch_index_bounds(0, 0, 0, 0, 16) == S::unknown);
    assert(classify_branch_index_bounds(INT64_MAX, INT64_MAX, 0, 2, 16) == S::unknown);
    assert(classify_branch_index_bounds(1, 1, INT64_MAX, 1, 16) == S::unknown);
    assert(classify_branch_index_bounds(-1, -1, INT64_MIN, 1, 16) == S::unknown);
    assert(classify_branch_index_bounds(0, 0, 0, 1, 0) == S::within_or_one_past);

    SignedRange input;
    const auto signed_true = refine_signed_edge(SignedRelation::less, 4, 32, input, true);
    const auto signed_false = refine_signed_edge(SignedRelation::less, 4, 32, input, false);
    assert(signed_true.state == SignedRangeState::range);
    assert(signed_false.state == SignedRangeState::range);
    assert(signed_true.interval.maximum == 3);
    assert(signed_false.interval.minimum == 4);
    assert(classify_branch_index_bounds(signed_false.interval.minimum,
        signed_false.interval.maximum, 0, 4, 12) == S::outside);

    LowirValueInterval unsigned_input;
    const auto unsigned_true = refine_unsigned_edge(UnsignedRelation::less, 4, 32, unsigned_input, true);
    const auto unsigned_false = refine_unsigned_edge(UnsignedRelation::less, 4, 32, unsigned_input, false);
    assert(unsigned_true.state == UnsignedRangeState::range);
    assert(unsigned_false.state == UnsignedRangeState::range);
    assert(unsigned_true.interval.maximum == 3);
    assert(unsigned_false.interval.minimum == 4);
    assert(refine_unsigned_edge(UnsignedRelation::less, 0, 32, unsigned_input, true).state ==
        UnsignedRangeState::contradictory);
}
