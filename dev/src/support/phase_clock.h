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
inline constexpr bool phase_elapsed_ns(PhaseMark begin,PhaseMark end,unsigned long long& out) noexcept {
    if(end.nanoseconds<begin.nanoseconds)return false;
    out=end.nanoseconds-begin.nanoseconds;
    return true;
}
inline constexpr bool phase_elapsed_ms(PhaseMark begin,PhaseMark end,double& out) noexcept {
    unsigned long long elapsed=0;
    if(!phase_elapsed_ns(begin,end,elapsed))return false;
    out=static_cast<double>(elapsed)/1000000.0;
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
inline unsigned long long nanoseconds_since(PhaseMark begin) {
    unsigned long long result;
    if(!phase_elapsed_ns(begin,phase_now(),result))throw std::runtime_error("monotonic phase clock moved backwards");
    return result;
}
inline double milliseconds_since(PhaseMark begin) {
    return static_cast<double>(nanoseconds_since(begin))/1000000.0;
}

// Count nested requests but time their union. Each action owns its timers.
struct PhaseCounter {
    unsigned long long elapsed = 0, calls = 0;
    unsigned depth = 0;
    bool valid = true;
};
struct HeaderPhases {
    PhaseCounter frontend, tokens, lookup, disk_image, sdk_image, semantic, instantiation, lowering, action;
};
class ScopedPhase {
    PhaseCounter* counter_;
    PhaseMark start_{};
public:
    explicit ScopedPhase(PhaseCounter* c) : counter_(c) {
        if(!c)return;
        ++c->calls;
        if(c->depth++==0)start_=phase_now();
    }
    ScopedPhase(const ScopedPhase&)=delete;
    ScopedPhase& operator=(const ScopedPhase&)=delete;
    ~ScopedPhase() { finish(); }
    void finish() noexcept {
        auto* c=counter_;
        counter_=nullptr;
        if(!c||--c->depth!=0)return;
        unsigned long long ns=0;
        try {
            if(!phase_elapsed_ns(start_,phase_now(),ns)||c->elapsed+ns<c->elapsed)c->valid=false;
            else c->elapsed+=ns;
        } catch(const std::runtime_error&) {
            c->valid=false;
        }
    }
};
}
