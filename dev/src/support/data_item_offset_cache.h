// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <utility>
#include <vector>
#include "support/bounded_hash_owner.h"

namespace lowir {

// Sparse byte positions for immutable initializer spans. This is the
// optimizer's actual single-owner cache, not a general unordered_map.
// The production caller supplies the original item-layout advance;
// cached positions are not valid once Program's initializer span changes.
class DataItemOffsetCache {
    using Offsets = std::vector<uint64_t>;
    using Table = cxc::support::BoundedHashOwner<uint64_t, Offsets>;
    Table table_;
public:
    static constexpr uint32_t stride = 64;
    static constexpr uint32_t threshold = 4096;

    explicit DataItemOffsetCache(std::size_t limit = Table::maximum_entries)
        : table_(limit) {}

    std::size_t entry_count() const noexcept { return table_.size(); }
    const Table::Work& association_work() const noexcept { return table_.work(); }

    template<class Advance>
    uint32_t seek(uint32_t first, uint32_t count, uint64_t want,
                  uint64_t& at, Advance&& advance)
    {
        at = 0;
        if (count <= threshold)
            return 0;

        const uint64_t key = (static_cast<uint64_t>(first) << 32) | count;
        const Offsets* offsets = table_.find(key);
        if (!offsets) {
            // Build entirely in a private owner. If layout evaluation or
            // allocation throws, no partial cache row can be observed.
            Offsets staged;
            staged.reserve((count - 1) / stride + 1);
            uint64_t cursor = 0;
            for (uint32_t i = 0; i < count; ++i) {
                if (i % stride == 0)
                    staged.push_back(cursor);
                cursor = advance(i, cursor);
            }
            const auto published = table_.get_or_insert(key);
            if (published.inserted)
                *published.value = std::move(staged);
            offsets = published.value;
        }

        // Equivalent to upper_bound(want)-1 over the monotonic sparse
        // positions, including equal positions from zero-sized items.
        // The first position is always zero for count > threshold.
        std::size_t lo = 0, hi = offsets->size();
        while (lo < hi) {
            const std::size_t mid = lo + (hi - lo) / 2;
            if ((*offsets)[mid] <= want)
                lo = mid + 1;
            else
                hi = mid;
        }
        const std::size_t found = lo - 1;
        at = (*offsets)[found];
        return static_cast<uint32_t>(found) * stride;
    }
};

} // namespace lowir
