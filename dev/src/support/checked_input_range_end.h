// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
namespace cxc::interpretation {
// Zero refuses invalid native argv input ranges. The actual offset must
// follow argv[0], so every valid end remains nonzero even for count zero.
inline std::size_t checked_input_range_end(std::size_t total,std::size_t offset,std::size_t count) noexcept {
    if (offset == 0ul || offset > total || count > total - offset) return 0ul;
    return offset + count;
}
}
