// SPDX-License-Identifier: Apache-2.0
#pragma once
namespace cxc_native_clock {
// Exact checked normalized nanoseconds, publishing only on success.
static constexpr bool checked_nanoseconds(unsigned long long seconds,unsigned long long fraction,
                                          unsigned long long& out) noexcept {
    constexpr unsigned long long scale=1000000000ULL;
    constexpr unsigned long long maximum=~0ULL;
    if(fraction>=scale||seconds>(maximum-fraction)/scale)return false;
    out=seconds*scale+fraction;
    return true;
}
}
