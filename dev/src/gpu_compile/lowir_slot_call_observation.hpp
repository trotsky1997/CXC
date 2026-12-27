// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "lowir_slot_init_partitions.hpp"
#include <utility>

namespace cxc { namespace gpu_compile { namespace detail {

// Callers have already checked the actual symbol and local slot owner in
// their distinct array-view or mutable-bool branch. Only append those IDs.
inline void append_slot_call_observation(
    std::vector<std::pair<uint32_t,lowir::SlotId>>& records,
    uint32_t symbol, lowir::SlotId slot) {
    records.push_back(std::pair<uint32_t,lowir::SlotId>{symbol,slot});
}

} } } // namespace cxc::gpu_compile::detail
