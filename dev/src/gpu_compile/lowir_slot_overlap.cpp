#include "gpu_compile/lowir_slot_overlap.hpp"

#include <limits>

namespace cxc { namespace gpu_compile {
namespace {

bool range_end(const LowirMemoryAccessRange& range, std::int64_t& end) noexcept {
    if ((range.status != LowirMemoryRangeStatus::within_slot &&
         range.status != LowirMemoryRangeStatus::outside_slot) ||
        range.slot_id == lowir::kNoId || !range.has_access_width ||
        range.access_width_bytes == 0) {
        return false;
    }

    const auto maximum = (std::numeric_limits<std::int64_t>::max)();
    // Unsigned subtraction also handles negative offsets, including INT64_MIN.
    const auto room = static_cast<std::uint64_t>(maximum) -
                      static_cast<std::uint64_t>(range.byte_offset);
    if (range.access_width_bytes > room) return false;

    if (range.byte_offset >= 0) {
        end = range.byte_offset + static_cast<std::int64_t>(range.access_width_bytes);
    } else {
        const auto magnitude = std::uint64_t{0} -
                               static_cast<std::uint64_t>(range.byte_offset);
        if (range.access_width_bytes >= magnitude) {
            end = static_cast<std::int64_t>(range.access_width_bytes - magnitude);
        } else {
            const auto remaining = magnitude - range.access_width_bytes;
            // Width is nonzero, so remaining fits in int64_t.
            end = -static_cast<std::int64_t>(remaining);
        }
    }
    return true;
}

bool slot_index_before(const std::vector<LowirMemoryAccessRange>& accesses,
                       std::size_t a, std::size_t b) noexcept {
    const auto& first = accesses[a];
    const auto& second = accesses[b];
    if (first.slot_id != second.slot_id) return first.slot_id < second.slot_id;
    if (first.byte_offset != second.byte_offset) {
        return first.byte_offset < second.byte_offset;
    }
    return a < b;
}

void exchange_slot_index(std::size_t& first, std::size_t& second) noexcept {
    const auto saved = first;
    first = second;
    second = saved;
}

void sift_slot_indices(const std::vector<LowirMemoryAccessRange>& accesses,
                       std::vector<std::size_t>& order,
                       std::size_t root, std::size_t end) {
    // root < end / 2 bounds both the child calculation and access.
    while (root < end / 2) {
        std::size_t child = root * 2 + 1;
        if (child + 1 < end && slot_index_before(accesses, order[child], order[child + 1])) ++child;
        if (!slot_index_before(accesses, order[root], order[child])) break;
        exchange_slot_index(order[root], order[child]);
        root = child;
    }
}

void order_slot_indices(const std::vector<LowirMemoryAccessRange>& accesses,
                        std::vector<std::size_t>& order) {
    const auto n = order.size();
    for (std::size_t root = n / 2; root != 0;) sift_slot_indices(accesses, order, --root, n);
    for (std::size_t end = n; end > 1;) {
        --end;
        exchange_slot_index(order[0], order[end]);
        sift_slot_indices(accesses, order, 0, end);
    }
}

} // namespace

LowirSlotOverlap classify_lowir_slot_overlap(
    const LowirMemoryAccessRange& first,
    const LowirMemoryAccessRange& second) noexcept {
    std::int64_t first_end = 0;
    std::int64_t second_end = 0;
    if (first.slot_id != second.slot_id || !range_end(first, first_end) ||
        !range_end(second, second_end)) {
        return LowirSlotOverlap::unknown;
    }
    if (first_end <= second.byte_offset || second_end <= first.byte_offset) {
        return LowirSlotOverlap::disjoint;
    }
    return LowirSlotOverlap::overlap;
}

LowirAdjacentSlotOverlaps adjacent_lowir_slot_overlaps(
    const std::vector<LowirMemoryAccessRange>& accesses, std::size_t max_pairs) {
    LowirAdjacentSlotOverlaps result;
    std::vector<std::size_t> order;
    order.reserve(accesses.size());
    for (std::size_t i = 0; i < accesses.size(); ++i) {
        std::int64_t end = 0;
        if (range_end(accesses[i], end)) {
            order.push_back(i);
        } else {
            ++result.skipped;
        }
    }
    order_slot_indices(accesses, order);
    for (std::size_t i = 1; i < order.size(); ++i) {
        const auto& first = accesses[order[i - 1]];
        const auto& second = accesses[order[i]];
        if (first.slot_id != second.slot_id) continue;
        if (result.pairs.size() == max_pairs) {
            result.truncated = true;
            break;
        }
        result.pairs.push_back({first.slot_id, first.instruction, second.instruction,
                                classify_lowir_slot_overlap(first, second)});
    }
    return result;
}

} } // namespace cxc::gpu_compile
