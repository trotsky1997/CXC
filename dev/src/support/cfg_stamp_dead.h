// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace opt::detail {
// Exact original reset of the uint32_t epoch stamps; every existing
// element is written, including already-zero ones. No reallocations.
template<bool Observe=false>
inline void cfg_reset_stamps(std::vector<std::uint32_t>& stamps,
                             std::size_t* writes=nullptr) noexcept {
    for (std::size_t i=0;i<stamps.size();++i) {
        stamps[i]=0;
        if constexpr (Observe) {
            if (writes) ++*writes;
        }
    }
}
// The original find searched for the exact dead-marker byte 1, not
// any nonzero value. Preserve short circuit and stable vector ownership.
template<bool Observe=false>
inline bool cfg_has_dead_block(const std::vector<std::uint8_t>& dead,
                               std::size_t* reads=nullptr) noexcept {
    for (std::size_t i=0;i<dead.size();++i) {
        const auto value=dead[i];
        if constexpr (Observe) {
            if (reads) ++*reads;
        }
        if (value==1) return true;
    }
    return false;
}
}
