#include "gpu_compile/lowir_slot_overlap.hpp"

#include <cassert>
#include <limits>
#include <vector>

using namespace cxc::gpu_compile;

namespace {

LowirMemoryAccessRange access_range(lowir::InstId instruction, std::uint32_t slot,
                                   std::int64_t offset, std::uint64_t width) {
    LowirMemoryAccessRange range;
    range.instruction = instruction;
    range.slot_id = slot;
    range.byte_offset = offset;
    range.access_width_bytes = width;
    range.has_access_width = true;
    range.status = LowirMemoryRangeStatus::within_slot;
    return range;
}

void test_classification() {
    const auto a = access_range(10, 3, 0, 8);
    const auto b = access_range(11, 3, 7, 2);
    const auto c = access_range(12, 3, 8, 4);
    assert(classify_lowir_slot_overlap(a, b) == LowirSlotOverlap::overlap);
    assert(classify_lowir_slot_overlap(b, a) == LowirSlotOverlap::overlap);
    assert(classify_lowir_slot_overlap(a, a) == LowirSlotOverlap::overlap);
    assert(classify_lowir_slot_overlap(a, c) == LowirSlotOverlap::disjoint);
    assert(classify_lowir_slot_overlap(c, a) == LowirSlotOverlap::disjoint);
    assert(classify_lowir_slot_overlap(a, access_range(13, 4, 0, 8)) == LowirSlotOverlap::unknown);
    assert(classify_lowir_slot_overlap(a, access_range(14, 3, 1, 0)) == LowirSlotOverlap::unknown);
    auto unknown = a;
    unknown.status = LowirMemoryRangeStatus::unknown;
    assert(classify_lowir_slot_overlap(a, unknown) == LowirSlotOverlap::unknown);
    unknown.status = LowirMemoryRangeStatus::overflow;
    assert(classify_lowir_slot_overlap(a, unknown) == LowirSlotOverlap::unknown);
    unknown = a;
    unknown.has_access_width = false;
    assert(classify_lowir_slot_overlap(a, unknown) == LowirSlotOverlap::unknown);
    unknown = a;
    unknown.slot_id = lowir::kNoId;
    assert(classify_lowir_slot_overlap(unknown, unknown) == LowirSlotOverlap::unknown);
}

void test_signed_boundaries() {
    const auto maximum = (std::numeric_limits<std::int64_t>::max)();
    const auto minimum = (std::numeric_limits<std::int64_t>::min)();
    const auto widest = (std::numeric_limits<std::uint64_t>::max)();
    auto negative = access_range(1, 2, -4, 5);
    negative.status = LowirMemoryRangeStatus::outside_slot;
    assert(classify_lowir_slot_overlap(negative, access_range(2, 2, 0, 1)) == LowirSlotOverlap::overlap);
    assert(classify_lowir_slot_overlap(negative, access_range(3, 2, 1, 1)) == LowirSlotOverlap::disjoint);
    assert(classify_lowir_slot_overlap(access_range(4, 2, maximum, 1), negative) == LowirSlotOverlap::unknown);
    assert(classify_lowir_slot_overlap(access_range(5, 2, maximum - 1, 1), negative) == LowirSlotOverlap::disjoint);
    const auto full = access_range(6, 2, minimum, widest);
    assert(classify_lowir_slot_overlap(full, negative) == LowirSlotOverlap::overlap);
    assert(classify_lowir_slot_overlap(full, access_range(7, 2, maximum, 1)) == LowirSlotOverlap::unknown);
    assert(classify_lowir_slot_overlap(full, access_range(8, 2, maximum, 0)) == LowirSlotOverlap::unknown);
    assert(classify_lowir_slot_overlap(access_range(9, 2, minimum, 1),
                                       access_range(10, 2, minimum + 1, 1)) == LowirSlotOverlap::disjoint);
}

void test_adjacent_query() {
    auto unknown = access_range(99, 3, 0, 4);
    unknown.status = LowirMemoryRangeStatus::unknown;
    const std::vector<LowirMemoryAccessRange> ranges{
        access_range(30, 3, 8, 4), access_range(20, 3, 0, 10),
        access_range(40, 4, 0, 4), access_range(10, 3, 0, 1), unknown,
        access_range(50, 4, 4, 4)};
    const auto all = adjacent_lowir_slot_overlaps(ranges, 10);
    assert(all.skipped == 1 && !all.truncated && all.pairs.size() == 3);
    assert(all.pairs[0].slot_id == 3 && all.pairs[0].first == 20 && all.pairs[0].second == 10);
    assert(all.pairs[0].relation == LowirSlotOverlap::overlap);
    assert(all.pairs[1].first == 10 && all.pairs[1].second == 30);
    assert(all.pairs[1].relation == LowirSlotOverlap::disjoint);
    assert(all.pairs[2].slot_id == 4 && all.pairs[2].first == 40 && all.pairs[2].second == 50);
    assert(all.pairs[2].relation == LowirSlotOverlap::disjoint);
    const auto limited = adjacent_lowir_slot_overlaps(ranges, 2);
    assert(limited.pairs.size() == 2 && limited.truncated && limited.skipped == 1);
    const auto zero = adjacent_lowir_slot_overlaps(ranges, 0);
    assert(zero.pairs.empty() && zero.truncated);
    const auto empty = adjacent_lowir_slot_overlaps({}, 0);
    assert(empty.pairs.empty() && !empty.truncated && empty.skipped == 0);
    const auto singletons = adjacent_lowir_slot_overlaps(
        {access_range(1, 1, 0, 1), access_range(2, 2, 0, 1)}, 0);
    assert(singletons.pairs.empty() && !singletons.truncated);
}

void test_reverse_ties_and_cap() {
    std::vector<LowirMemoryAccessRange> ranges;
    const auto minimum = (std::numeric_limits<std::int64_t>::min)();
    const auto maximum = (std::numeric_limits<std::int64_t>::max)();
    for (std::uint32_t k = 35; k != 0;) {
        --k;
        // Reverse offset groups; equal groups preserve their original input order.
        ranges.push_back(access_range(101 + 2 * k, 7, 2 * k, 1));
        ranges.push_back(access_range(100 + 2 * k, 7, 2 * k, 1));
    }
    ranges.push_back(access_range(11, 2, minimum + 1, 1));
    ranges.push_back(access_range(10, 2, minimum, 1));
    auto unknown = access_range(90, 7, 0, 1);
    unknown.status = LowirMemoryRangeStatus::unknown;
    ranges.push_back(unknown);
    ranges.push_back(access_range(91, 7, 0, 0));
    ranges.push_back(access_range(92, 7, maximum, 1));
    assert(ranges.size() == 75);
    const auto all = adjacent_lowir_slot_overlaps(ranges, 70);
    assert(all.skipped == 3 && all.pairs.size() == 70 && !all.truncated);
    assert(all.pairs[0].slot_id == 2 && all.pairs[0].first == 10 && all.pairs[0].second == 11);
    assert(all.pairs[0].relation == LowirSlotOverlap::disjoint);
    for (std::uint32_t k = 0; k < 35; ++k) {
        const auto& same = all.pairs[1 + 2 * k];
        assert(same.slot_id == 7 && same.first == 101 + 2 * k && same.second == 100 + 2 * k);
        assert(same.relation == LowirSlotOverlap::overlap);
        if (k + 1 < 35) {
            const auto& next = all.pairs[2 + 2 * k];
            assert(next.slot_id == 7 && next.first == 100 + 2 * k && next.second == 103 + 2 * k);
            assert(next.relation == LowirSlotOverlap::disjoint);
        }
    }
    const auto capped = adjacent_lowir_slot_overlaps(ranges, 68);
    assert(capped.skipped == 3 && capped.truncated && capped.pairs.size() == 68);
    for (std::size_t i = 0; i < capped.pairs.size(); ++i) {
        const auto& a = capped.pairs[i];
        const auto& b = all.pairs[i];
        assert(a.slot_id == b.slot_id && a.first == b.first && a.second == b.second && a.relation == b.relation);
    }
    // The input record order and equal-offset identities remain intact.
    assert(ranges[0].instruction == 169 && ranges[1].instruction == 168);
    assert(ranges[68].instruction == 101 && ranges[69].instruction == 100);
}

} // namespace

int main() {
    test_classification();
    test_signed_boundaries();
    test_adjacent_query();
    test_reverse_ties_and_cap();
}
