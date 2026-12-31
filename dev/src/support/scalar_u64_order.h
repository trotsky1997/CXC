// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstdint>

namespace cxc::support {
// Exact unsigned order by value; no signed/narrow conversion or arithmetic.
static inline std::uint64_t minimum_u64(std::uint64_t a,std::uint64_t b) noexcept {
    return b<a?b:a;
}
static inline std::uint64_t maximum_u64(std::uint64_t a,std::uint64_t b) noexcept {
    return a<b?b:a;
}
}
