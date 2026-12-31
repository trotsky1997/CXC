// SPDX-License-Identifier: Apache-2.0
#include "support/phase_clock.h"
#include <cx/native_output.hpp>
#include "../../../../sdk/runtime/clock_nanoseconds.hpp"
#ifdef CX_PHASE_CLOCK_DIRECT
#include "../../../../sdk/runtime/include/cx/clocks.hpp"
#endif
using cxc::support::phase_now;
using cxc::support::milliseconds_since;
using cxc::support::phase_elapsed_ms;
static bool bounds() {
    constexpr unsigned long long maximum=~0ULL,scale=1000000000ULL;
    unsigned long long value=17;
    if(cxc_native_clock::checked_nanoseconds(1,scale,value)||value!=17)return false;
    if(!cxc_native_clock::checked_nanoseconds(maximum/scale,maximum%scale,value)||value!=maximum)return false;
    if(cxc_native_clock::checked_nanoseconds(maximum/scale,maximum%scale+1,value)||value!=maximum)return false;
    if(cxc_native_clock::checked_nanoseconds(maximum/scale+1,0,value)||value!=maximum)return false;
    if(!cxc_native_clock::checked_nanoseconds(3,21,value)||value!=3000000021ULL)return false;
    if(cxc::support::phase_elapsed_ns({2},{1},value)||value!=3000000021ULL)return false;
    if(!cxc::support::phase_elapsed_ns({maximum},{maximum},value)||value)return false;
    if(!cxc::support::phase_elapsed_ns({0},{maximum},value)||value!=maximum)return false;
    double elapsed=7;
    if(phase_elapsed_ms({5},{4},elapsed)||elapsed!=7)return false;
    if(!phase_elapsed_ms({maximum},{maximum},elapsed)||elapsed!=0)return false;
    if(!phase_elapsed_ms({maximum-1500000ULL},{maximum},elapsed)||elapsed!=1.5)return false;
    return true;
}
int main() {
    if(!bounds())return 1;
    unsigned long long first=0;
    if(!cx::native::read_monotonic_ns(first))return 2;
#ifdef CX_PHASE_CLOCK_DIRECT
    unsigned long long previous=0,realtime=0;
    if(!cxcrt_monotonic_ns(&previous)||previous<first||cxcrt_monotonic_ns(nullptr))return 3;
    if(!cxcrt_realtime_ns(&realtime)||!realtime||cxcrt_realtime_ns(nullptr))return 4;
    first=previous;
#endif
    const auto start=phase_now();
    if(start.nanoseconds<first)return 5;
    volatile unsigned int work=0;
    for(unsigned int i=0;i<10000;++i)work=work^i;
    const auto end=phase_now();
    if(work!=0||end.nanoseconds<=start.nanoseconds)return 6;
    double elapsed=0;
    if(!phase_elapsed_ms(start,end,elapsed)||elapsed<=0||milliseconds_since(start)<elapsed)return 7;
    auto& output=cx::native::standard_output();
    output.text("phase ").unsigned_decimal(end.nanoseconds-start.nanoseconds).character('\n').flush();
    return output.good()?42:8;
}
