// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "lowir_reaching_defs.hpp"
#include <set>
#include <utility>

namespace cxc { namespace gpu_compile { namespace detail {

// Exact reaching-use row: copy ordered unique scalar IDs from the actual
// source set into one reserved owner, then move the complete row.
inline void append_reaching_definition_use(std::vector<ReachingDefinitionUse>& loads,
                                           std::uint32_t slot,std::uint32_t instruction,
                                           const std::set<std::uint32_t>& definitions) {
    ReachingDefinitionUse row{slot,instruction,{}};
    row.definitions.reserve(definitions.size());
    for(auto id:definitions)row.definitions.push_back(id);
    loads.push_back(std::move(row));
}

} } } // namespace cxc::gpu_compile::detail
