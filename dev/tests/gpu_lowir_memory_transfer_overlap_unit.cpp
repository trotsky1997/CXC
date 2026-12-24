#include "gpu_compile/lowir_memory_transfer_overlap.hpp"

#include <cassert>
#include <cstdint>
#include <limits>

using namespace cxc::gpu_compile;

namespace {
using Relation = LowirTransferOverlap;

LowirTransferRange range(cxc::lowir::SlotId slot, std::int64_t offset, std::uint64_t bytes) {
    return {slot, offset, bytes};
}

void test_transfer_ranges() {
    const auto a = range(1, 4, 8);
    auto r = classify_lowir_transfer_overlap(a, a);
    assert(r.same_slot && r.relation == Relation::same_range);
    r = classify_lowir_transfer_overlap(a, range(2, 4, 8));
    assert(!r.same_slot && r.relation == Relation::disjoint);
    r = classify_lowir_transfer_overlap(a, range(1, 12, 3));
    assert(r.same_slot && r.relation == Relation::disjoint);
    assert(classify_lowir_transfer_overlap(a, range(1, 11, 3)).relation == Relation::potential_overlap);
    assert(classify_lowir_transfer_overlap(range(1, 11, 3), a).relation == Relation::potential_overlap);
    assert(classify_lowir_transfer_overlap(a, range(1, 4, 2)).relation == Relation::potential_overlap);
    assert(classify_lowir_transfer_overlap(a, range(1, 6, 0)).relation == Relation::disjoint);
}

void test_missing_facts() {
    const auto a = range(1, 0, 4);
    auto r = classify_lowir_transfer_overlap(a, {1, std::nullopt, 4});
    assert(r.same_slot && r.relation == Relation::unknown);
    r = classify_lowir_transfer_overlap(a, {1, 0, std::nullopt});
    assert(r.same_slot && r.relation == Relation::unknown);
    r = classify_lowir_transfer_overlap(a, {});
    assert(!r.same_slot && r.relation == Relation::unknown);
    assert(classify_lowir_transfer_overlap({}, {}).relation == Relation::unknown);
}

void test_extreme_offsets() {
    const auto lo = (std::numeric_limits<std::int64_t>::min)();
    const auto hi = (std::numeric_limits<std::int64_t>::max)();
    const auto width = (std::numeric_limits<std::uint64_t>::max)();
    assert(classify_lowir_transfer_overlap(range(1, lo, width), range(1, hi, 1)).relation == Relation::disjoint);
    assert(classify_lowir_transfer_overlap(range(1, hi, 2), range(1, hi - 1, 2)).relation == Relation::potential_overlap);
    assert(classify_lowir_transfer_overlap(range(1, -4, 8), range(1, 0, 4)).relation == Relation::potential_overlap);
}
} // namespace

int main() {
    test_transfer_ranges();
    test_missing_facts();
    test_extreme_offsets();
}
