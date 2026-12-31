// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>
#include <utility>

namespace opt::detail {
// A definition/use edge owns both scalar block IDs. The original
// make_pair call copied these lvalues; neither endpoint is a borrow.
static inline std::pair<std::uint32_t,std::uint32_t>
cfg_block_edge(std::uint32_t definition,std::uint32_t use) noexcept {
    return {definition,use};
}
}
