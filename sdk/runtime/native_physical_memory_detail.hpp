// SPDX-License-Identifier: Apache-2.0
#pragma once
namespace cx::native::detail {
// Same arithmetic used by the real provider and direct unit witness.
// Zero cannot be a valid memory-capacity result. Guard the divisor
// before division and bound total before actual unsigned multiplication.
static inline unsigned long long checked_physical_memory_bytes(
    unsigned long long total,unsigned int unit) noexcept {
    constexpr unsigned long long maximum=18446744073709551615ull;
    if(!total || !unit || total>maximum/unit)
        return 0;
    return total*unit;
}
}
