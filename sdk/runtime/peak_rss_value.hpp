// SPDX-License-Identifier: Apache-2.0
#pragma once
namespace cxc_native_resource {
// Kernel/Linux hosted rusage's signed KiB value. Never publish a negative
// value or invent a replacement measurement.
static constexpr bool checked_peak_rss_kib(long observed,unsigned long long& out) noexcept {
    if(observed<0)return false;
    out=static_cast<unsigned long long>(observed);
    return true;
}
}
