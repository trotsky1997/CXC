// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stdexcept>
#if __STDC_HOSTED__ && defined(__linux__)
#include <sys/resource.h>
#include "../../../sdk/runtime/peak_rss_value.hpp"
#elif !__STDC_HOSTED__ && defined(__linux__) && defined(__x86_64__)
#include <cx/native_platform_linux.hpp>
#endif
namespace cxc::support {
// The sole actual process high-water metric reported as peak_rss_kb.
// Hosted maintenance on Linux and Native selected Linux x64 share KiB.
// No unverified platform unit conversion, fabricated zero, or telemetry-off.
inline unsigned long long peak_rss_kib() {
    unsigned long long result=0;
#if __STDC_HOSTED__ && defined(__linux__)
    struct rusage usage{};
    if(getrusage(RUSAGE_SELF,&usage)!=0||
       !cxc_native_resource::checked_peak_rss_kib(usage.ru_maxrss,result))
        throw std::runtime_error("process peak RSS query failed");
#elif !__STDC_HOSTED__ && defined(__linux__) && defined(__x86_64__)
    if(!cx::native::read_peak_rss_kib(result))
        throw std::runtime_error("process peak RSS query failed");
#else
    throw std::runtime_error("process peak RSS unsupported on this target");
#endif
    return result;
}
}
