// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "lowir_slot_init_partitions.hpp"
#include <algorithm>

namespace cxc { namespace gpu_compile { namespace detail {

// Only the production validator's ordered, disjoint physical table is valid
// here. This lookup does not validate arbitrary region tables.
struct SlotRegionBefore {
    uint64_t offset;
    std::size_t* measured_comparisons;

    bool operator()(const LowirObjectFieldRegion& region, lowir::SlotId slot) const noexcept {
        if (measured_comparisons) *measured_comparisons += 1;
        return region.slot < slot || (region.slot == slot && region.byte_offset < offset);
    }
};

inline const LowirObjectFieldRegion* find_checked_slot_region(
    const std::vector<LowirObjectFieldRegion>& regions, lowir::SlotId slot,
    uint64_t offset, std::size_t* measured_comparisons = nullptr) {
    const auto it = std::lower_bound(regions.begin(), regions.end(), slot,
                                    SlotRegionBefore{offset, measured_comparisons});
    if (it == regions.end() || it->slot != slot || it->byte_offset != offset)
        return nullptr;
    return &*it;
}

} } } // namespace cxc::gpu_compile::detail
