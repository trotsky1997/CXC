// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "opt/function_ir.h"
#include <algorithm>
#include <utility>

namespace opt::analysis {
inline bool stale(const std::vector<uint32_t>& fresh, const std::vector<uint32_t>& kept)
{
    return fresh.size() != kept.size() || !std::equal(fresh.begin(), fresh.end(), kept.begin());
}

// Exchange the complete graph owner, including dominator and traversal
// scratch. Keeping each vector's allocation is the purpose of this pool.
inline void exchange_cfg(Cfg& current, Cfg& spare)
{
    Cfg previous = std::move(current);
    current = std::move(spare);
    spare = std::move(previous);
}
} // namespace opt::analysis
