// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "lowir_init_facts.hpp"

namespace cxc { namespace gpu_compile { namespace detail {

// Capacity, field mapping and graph seeding are responsibilities of the
// existing partition lowerer. This role only appends one empty owned graph.
inline void append_empty_slot_init_partition(std::vector<LowirInitFacts>& partitions) {
    partitions.push_back(LowirInitFacts{});
}

} } } // namespace cxc::gpu_compile::detail
