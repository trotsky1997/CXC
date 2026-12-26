// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "scalar_u64_order.h"

namespace opt::detail {
// The CFG selector is already normalized to its unsigned 64-bit bit
// pattern. Preserve that exact ordering, with no arithmetic or widening.
static inline std::uint64_t cfg_switch_min(std::uint64_t low,
                                           std::uint64_t bits) noexcept {
    return cxc::support::minimum_u64(low,bits);
}
static inline std::uint64_t cfg_switch_max(std::uint64_t high,
                                           std::uint64_t bits) noexcept {
    return cxc::support::maximum_u64(high,bits);
}
}
