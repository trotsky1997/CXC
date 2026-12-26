// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <stdexcept>
#if __STDC_HOSTED__
#include <chrono>
#else
#include <cx/native_platform_linux.hpp>
#endif
namespace cxc::support {
struct PhaseMark {unsigned long long nanoseconds;};
// Equal samples are legitimate; do not manufacture zero on invalid/reversed
// measurement. Difference before conversion avoids epoch precision loss.
inline constexpr bool phase_elapsed_ms(PhaseMark begin,PhaseMark end,double& out) noexcept {
    if(end.nanoseconds<begin.nanoseconds)return false;
    out=static_cast<double>(end.nanoseconds-begin.nanoseconds)/1000000.0;
    return true;
}
inline PhaseMark phase_now() {
#if __STDC_HOSTED__
    const auto captured=std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    if(captured<0)throw std::runtime_error("monotonic phase clock read failed");
    return {static_cast<unsigned long long>(captured)};
#else
    unsigned long long captured=0;
    if(!cx::native::read_monotonic_ns(captured))throw std::runtime_error("monotonic phase clock read failed");
    return {captured};
#endif
}
inline double milliseconds_since(PhaseMark begin) {
    double result;
    if(!phase_elapsed_ms(begin,phase_now(),result))throw std::runtime_error("monotonic phase clock moved backwards");
    return result;
}
}
