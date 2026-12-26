// SPDX-License-Identifier: Apache-2.0
#pragma once
namespace cxc_native_descriptor {
// Linux x86-64 raw descriptor operations return an int or negative errno.
// Refuse any out-of-ABI value rather than silently truncating it.
static inline int checked_descriptor_result(long raw) noexcept {
    if (raw < -2147483648l || raw > 2147483647l) return -75; // Linux EOVERFLOW
    return static_cast<int>(raw);
}
}
