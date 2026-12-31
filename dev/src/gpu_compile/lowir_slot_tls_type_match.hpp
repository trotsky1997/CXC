// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "lowir_slot_init_partitions.hpp"

namespace cxc { namespace gpu_compile { namespace detail {

// The actual closed TLS owner was identified from this immutable table.
// Fail closed on a missing key or mismatched physical type; never insert.
inline bool matches_slot_tls_type(const LowirTlsRegions& regions, uint32_t symbol,
                                  const lowir::Type& expected) {
    const auto it=regions.find(symbol);
    return it!=regions.end() && expected==it->second;
}

} } } // namespace cxc::gpu_compile::detail
