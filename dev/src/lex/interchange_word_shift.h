// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace cxc::lex::detail {

// Actual interchange integer storage: nonnegative little-endian
// uint32_t limbs. Grow once before publishing any shifted word.
static inline void ShiftInterchangeWordsLeft(std::vector<uint32_t>& a, int64_t bits) {
    if (bits < 0) throw std::length_error("negative interchange left shift");
    if (a.empty() || bits == 0) return;
    const std::size_t old = a.size();
    const uint64_t words64 = static_cast<uint64_t>(bits) / 32;
    const unsigned rest = static_cast<unsigned>(bits % 32);
    const uint32_t top = rest ? a.back() >> (32 - rest) : 0u;
    const std::size_t carry = top ? 1u : 0u;
    const std::size_t available = a.max_size() - old;
    if (words64 > available || carry > available - static_cast<std::size_t>(words64))
        throw std::length_error("interchange left shift exceeds vector max_size");
    const std::size_t words = static_cast<std::size_t>(words64);
    const std::size_t count = old + words + carry;
    // For uint32_t the actual vector resize has nonthrowing element
    // construction/move. On allocation failure the old owner is intact;
    // any successful resize initializes the new tail.
    if (count != old) a.resize(count);
    for (std::size_t i = old; i != 0;) {
        --i;
        const uint32_t current = a[i];
        // Destinations are at or above the original index; reverse
        // traversal leaves i-1 untouched until this iteration reads it.
        const uint32_t previous = rest && i ? a[i - 1] >> (32 - rest) : 0u;
        a[i + words] = rest ? (current << rest) | previous : current;
    }
    if (carry) a[old + words] = top;
    for (std::size_t i = 0; i < words; ++i) a[i] = 0u;
}

} // namespace cxc::lex::detail
