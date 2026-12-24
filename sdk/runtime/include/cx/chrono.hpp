// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/chrono.hpp requires --runtime=freestanding"
#endif
#include <chrono>
#include "chrono_clock.hpp"
#ifndef __CX_FREESTANDING_CHRONO
#error "the standalone chrono clock declarations must be installed with the CX SDK headers"
#endif

namespace cx::rt {
using clock_status = ::CxChronoStatus;

inline clock_status try_system_clock_now(std::chrono::system_clock::time_point& out) noexcept {
    long long count;
    const auto status = cxcrt_chrono_system_read(&count);
    if (status == clock_status::success)
        out = std::chrono::system_clock::time_point(std::chrono::system_clock::duration(count));
    return status;
}

inline clock_status try_steady_clock_now(std::chrono::steady_clock::time_point& out) noexcept {
    long long count;
    const auto status = cxcrt_chrono_steady_read(&count);
    if (status == clock_status::success)
        out = std::chrono::steady_clock::time_point(std::chrono::steady_clock::duration(count));
    return status;
}

inline clock_status try_system_clock_from_seconds(
    long long seconds, std::chrono::system_clock::time_point& out) noexcept {
    long long count;
    const auto status = cxcrt_chrono_from_seconds(seconds, &count);
    if (status == clock_status::success)
        out = std::chrono::system_clock::time_point(std::chrono::system_clock::duration(count));
    return status;
}
}
