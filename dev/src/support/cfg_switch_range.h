// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>

namespace opt::detail {
// The CFG selector is already normalized to its unsigned 64-bit bit
// pattern. Preserve that exact ordering, with no arithmetic or widening.
static inline std::uint64_t cfg_switch_min(std::uint64_t low,
                                           std::uint64_t bits) noexcept {
    return bits < low ? bits : low;
}
static inline std::uint64_t cfg_switch_max(std::uint64_t high,
                                           std::uint64_t bits) noexcept {
    return high < bits ? bits : high;
}
}
