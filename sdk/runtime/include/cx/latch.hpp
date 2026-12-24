// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/latch.hpp requires --runtime=freestanding"
#endif
#include <cstddef>
#include <exception>
#include "condition_variable.hpp"
namespace std{
class latch{
    // The count has the full ptrdiff_t range. The native wait queue uses its
    // own 32-bit wake words and does not truncate a wide logical count.
    alignas(ptrdiff_t) ptrdiff_t remaining_;
    mutable mutex gate_;
    mutable condition_variable changed_;
public:
    static constexpr ptrdiff_t max()noexcept{return __PTRDIFF_MAX__;}
    constexpr explicit latch(ptrdiff_t expected)noexcept:remaining_(expected){
        if(expected<0 || expected>max())terminate();
    }
    latch(const latch&)=delete;
    latch& operator=(const latch&)=delete;
    void count_down(ptrdiff_t update=1){
        lock_guard lock(gate_);
        const auto current=__atomic_load_n(&remaining_,__ATOMIC_RELAXED);
        if(update<0 || update>current)terminate();
        const auto next=current-update;
        // The gate collects all preceding arrivals; release publishes the
        // writes to both waiting calls and lock-free try_wait observers.
        __atomic_store_n(&remaining_,next,__ATOMIC_RELEASE);
        if(!next)changed_.notify_all();
    }
    bool try_wait()const noexcept{return __atomic_load_n(&remaining_,__ATOMIC_ACQUIRE)==0;}
    void wait()const{
        if(try_wait())return;
        unique_lock lock(gate_);
        changed_.wait(lock,[this]{return try_wait();});
    }
    void arrive_and_wait(ptrdiff_t update=1){count_down(update);wait();}
};
}
#ifndef __cpp_lib_latch
#define __cpp_lib_latch 201907L
#endif
