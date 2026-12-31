// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "lowir_slot_init_partitions.hpp"
#include <utility>

namespace cxc { namespace gpu_compile { namespace detail {

// Actual previously validated TLS access identity: create a zero counter
// only for a new symbol, retain the existing node and update exactly one side.
inline void record_slot_tls_use(
    std::unordered_map<uint32_t,std::pair<std::size_t,std::size_t>>& counts,
    uint32_t symbol, bool is_load) {
    auto& uses=counts.try_emplace(symbol,std::pair<std::size_t,std::size_t>{0,0}).first->second;
    if(is_load)++uses.first;else ++uses.second;
}

} } } // namespace cxc::gpu_compile::detail
