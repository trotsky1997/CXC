// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace opt::detail {
// The original CFG compares vectors of scalar block IDs by value.
// No copy, allocation or general selected vector comparison API.
template<bool Observe=false>
inline bool cfg_layout_changed(const std::vector<std::uint32_t>& layout,
                               const std::vector<std::uint32_t>& previous,
                               std::size_t* compared=nullptr) noexcept {
    if (layout.size()!=previous.size()) return true;
    for (std::size_t i=0;i<layout.size();++i) {
        if constexpr (Observe) {
            if (compared) ++*compared;
        }
        if (layout[i]!=previous[i]) return true;
    }
    return false;
}
}
