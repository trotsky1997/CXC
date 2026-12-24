// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/mutex_variants.hpp requires the freestanding SDK; use <mutex> when hosted"
#endif
#include <cstddef>
#include <limits>
#include "condition_variable.hpp"
namespace cx::detail{
template<bool Recursive>class native_owned_mutex{
    alignas(unsigned) unsigned owner_=0;
    std::size_t depth_=0;
    static unsigned caller()noexcept{
        const auto value=cxcrt_thread_id();if(!value)std::terminate();return value;
    }
    bool acquire(unsigned self)noexcept{
        unsigned available=0;
        if(__atomic_compare_exchange_n(&owner_,&available,self,false,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED)){
            depth_=1;return true;
        }
        if constexpr(Recursive){
            if(available==self){
                if(depth_==std::numeric_limits<std::size_t>::max())return false;
                ++depth_;return true;
            }
        }
        return false;
    }
    bool recursive_limit(unsigned self)const noexcept{
        if constexpr(Recursive)return __atomic_load_n(&owner_,__ATOMIC_RELAXED)==self;
        else return false;
    }
    bool acquire_until(unsigned self,ticks end)noexcept{
        for(;;){
            if(acquire(self))return true;
            if(recursive_limit(self))return false;
            if(monotonic_ns()>=end)return acquire(self);
            const auto held=__atomic_load_n(&owner_,__ATOMIC_RELAXED);
            if(held && !timed_wait32(&owner_,held,end))return acquire(self);
        }
    }
public:
    constexpr native_owned_mutex()noexcept=default;
    native_owned_mutex(const native_owned_mutex&)=delete;
    native_owned_mutex& operator=(const native_owned_mutex&)=delete;
    void lock(){
        const auto self=caller();
        for(;;){
            if(acquire(self))return;
            const auto held=__atomic_load_n(&owner_,__ATOMIC_RELAXED);
            // Non-recursive reentry and recursion-depth exhaustion are the
            // freestanding equivalents of invalid/deadlock/resource errors.
            if(held==self)std::terminate();
            if(held)cxcrt_wait32(&owner_,held);
        }
    }
    bool try_lock()noexcept{return acquire(caller());}
    void unlock()noexcept{
        const auto self=caller();
        if(__atomic_load_n(&owner_,__ATOMIC_RELAXED)!=self || !depth_)std::terminate();
        if constexpr(Recursive){if(depth_>1){--depth_;return;}}
        depth_=0;__atomic_store_n(&owner_,0u,__ATOMIC_RELEASE);
        // Wake all: a timed waiter may abandon its attempt at its deadline.
        // It must not consume the only wake while other waiters remain asleep.
        cxcrt_wake32(&owner_,true);
    }
    template<class Rep,class Period>bool try_lock_for(const std::chrono::duration<Rep,Period>& duration){
        const auto self=caller();
        if(acquire(self))return true;
        if(recursive_limit(self) || !(duration.count()>0))return false;
        return acquire_until(self,timer_for(duration).end);
    }
    template<class Clock,class Duration>bool try_lock_until(const std::chrono::time_point<Clock,Duration>& end){
        const auto self=caller();
        for(;;){
            if(acquire(self))return true;
            if(recursive_limit(self))return false;
            const auto now=Clock::now();
            if(deadline_reached(end,now))return acquire(self);
            const auto timer=timer_until(end,now);
            const auto held=__atomic_load_n(&owner_,__ATOMIC_RELAXED);
            if(held)timed_wait32(&owner_,held,timer.end);
        }
    }
};
}
namespace std{
class timed_mutex{
    cx::detail::native_owned_mutex<false> state_;
public:
    constexpr timed_mutex()noexcept=default;
    timed_mutex(const timed_mutex&)=delete;
    timed_mutex& operator=(const timed_mutex&)=delete;
    void lock(){state_.lock();}
    bool try_lock()noexcept{return state_.try_lock();}
    void unlock()noexcept{state_.unlock();}
    template<class Rep,class Period>bool try_lock_for(const chrono::duration<Rep,Period>& duration){return state_.try_lock_for(duration);}
    template<class Clock,class Duration>bool try_lock_until(const chrono::time_point<Clock,Duration>& end){return state_.try_lock_until(end);}
};
class recursive_mutex{
    cx::detail::native_owned_mutex<true> state_;
public:
    constexpr recursive_mutex()noexcept=default;
    recursive_mutex(const recursive_mutex&)=delete;
    recursive_mutex& operator=(const recursive_mutex&)=delete;
    void lock(){state_.lock();}
    bool try_lock()noexcept{return state_.try_lock();}
    void unlock()noexcept{state_.unlock();}
};
class recursive_timed_mutex{
    cx::detail::native_owned_mutex<true> state_;
public:
    constexpr recursive_timed_mutex()noexcept=default;
    recursive_timed_mutex(const recursive_timed_mutex&)=delete;
    recursive_timed_mutex& operator=(const recursive_timed_mutex&)=delete;
    void lock(){state_.lock();}
    bool try_lock()noexcept{return state_.try_lock();}
    void unlock()noexcept{state_.unlock();}
    template<class Rep,class Period>bool try_lock_for(const chrono::duration<Rep,Period>& duration){return state_.try_lock_for(duration);}
    template<class Clock,class Duration>bool try_lock_until(const chrono::time_point<Clock,Duration>& end){return state_.try_lock_until(end);}
};
}
