// SPDX-License-Identifier: Apache-2.0
#include "../../../../sdk/runtime/include/cx/native_shared_count.hpp"
using Count=cx::rt::native_shared_detail::strong_count;

static_assert(sizeof(Count)==8 && alignof(Count)==8);
static_assert(Count::maximum==static_cast<unsigned long>(__LONG_MAX__));

extern "C" unsigned long observe_count(const Count& count) noexcept {return count.count();}
extern "C" bool retain_count(Count& count) noexcept {return count.try_retain();}
extern "C" unsigned long release_count(Count& count) noexcept {return count.release_one();}

int main() {
    Count count;
    if(observe_count(count)!=1)return 1;
    unsigned retained=0;
    for(unsigned i=0;i<1024;++i) {
        if(!retain_count(count))return 2;
        ++retained;
    }
    if(retained!=1024||observe_count(count)!=1025)return 3;
    unsigned released=0;
    for(unsigned i=0;i<1024;++i) {
        if(release_count(count)!=1025-i)return 4;
        ++released;
    }
    if(released!=1024||observe_count(count)!=1)return 5;
    if(release_count(count)!=1||observe_count(count)!=0||retain_count(count))return 6;
    Count saturated(Count::maximum-1);
    if(!retain_count(saturated)||observe_count(saturated)!=Count::maximum)return 7;
    if(retain_count(saturated)||observe_count(saturated)!=Count::maximum)return 8;
    if(release_count(saturated)!=Count::maximum||
       observe_count(saturated)!=Count::maximum-1)return 9;
    Count zero(0);
    if(retain_count(zero)||observe_count(zero)!=0)return 10;
    return 42;
}
