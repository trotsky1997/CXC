// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/semaphore.hpp requires --runtime=freestanding"
#endif
#include <cstddef>
#include <limits>
#include "condition_variable.hpp"
namespace cx::detail{
inline constexpr std::ptrdiff_t semaphore_maximum=
    sizeof(std::ptrdiff_t)>sizeof(unsigned)?static_cast<std::ptrdiff_t>(~0u):std::numeric_limits<std::ptrdiff_t>::max();
}
namespace std{
template<ptrdiff_t LeastMaxValue=__INT_MAX__>class counting_semaphore{
    static_assert(LeastMaxValue>=0 && LeastMaxValue<=cx::detail::semaphore_maximum);
    alignas(unsigned) unsigned count_=0;
public:
    static constexpr ptrdiff_t max()noexcept{return cx::detail::semaphore_maximum;}
    explicit counting_semaphore(ptrdiff_t desired)noexcept{
        if(desired<0 || desired>max())__builtin_trap();count_=static_cast<unsigned>(desired);
    }
    counting_semaphore(const counting_semaphore&)=delete;
    counting_semaphore& operator=(const counting_semaphore&)=delete;
    void release(ptrdiff_t update=1)noexcept{
        if(update<0 || update>max())__builtin_trap();if(!update)return;
        unsigned current=__atomic_load_n(&count_,__ATOMIC_RELAXED);
        const auto increment=static_cast<unsigned>(update);
        for(;;){
            if(current>static_cast<unsigned>(max())-increment)__builtin_trap();
            if(__atomic_compare_exchange_n(&count_,&current,current+increment,true,__ATOMIC_RELEASE,__ATOMIC_RELAXED))break;
        }
        cxcrt_wake32(&count_,update>1);
    }
    bool try_acquire()noexcept{
        unsigned current=__atomic_load_n(&count_,__ATOMIC_RELAXED);
        while(current)
            if(__atomic_compare_exchange_n(&count_,&current,current-1,true,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED))return true;
        return false;
    }
    void acquire()noexcept{
        while(!try_acquire())cxcrt_wait32(&count_,0);
    }
    template<class Rep,class Period>bool try_acquire_for(const chrono::duration<Rep,Period>& duration){
        if(try_acquire())return true;
        if(!(duration.count()>0))return false;
        const auto timer=cx::detail::timer_for(duration);
        for(;;){
            if(try_acquire())return true;
            if(!cx::detail::timed_wait32(&count_,0,timer.end))return try_acquire();
        }
    }
    template<class Clock,class Duration>bool try_acquire_until(const chrono::time_point<Clock,Duration>& end){
        for(;;){
            if(try_acquire())return true;
            const auto now=Clock::now();
            if(cx::detail::deadline_reached(end,now))return try_acquire();
            const auto timer=cx::detail::timer_until(end,now);
            cx::detail::timed_wait32(&count_,0,timer.end);
        }
    }
};
using binary_semaphore=counting_semaphore<1>;
}
#ifndef __cpp_lib_semaphore
#define __cpp_lib_semaphore 201907L
#endif
