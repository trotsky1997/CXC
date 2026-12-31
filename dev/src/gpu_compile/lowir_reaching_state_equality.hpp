// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

namespace cxc { namespace gpu_compile { namespace detail {

// Exact actual reaching-definition slot state, not a generic container API.
// Compare ordered slot positions; each owned set already compares its keys.
inline bool same_reaching_state(const std::vector<std::set<std::uint32_t>>& a,
                                const std::vector<std::set<std::uint32_t>>& b) {
    if(a.size()!=b.size())return false;
    for(std::size_t i=0;i<a.size();++i)
        if(!(a[i]==b[i]))return false;
    return true;
}

} } } // namespace cxc::gpu_compile::detail
