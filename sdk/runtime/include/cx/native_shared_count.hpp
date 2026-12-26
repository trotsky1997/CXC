// SPDX-License-Identifier: Apache-2.0
#pragma once

namespace cx::rt::native_shared_detail {
// Actual LP64 strong count. A relaxed count is observational only.
// Retain requires an existing live owner (no weak-owner resurrection).
// Last drop requires one live owner per calling handle and publishes
// prior owner effects with an acquire-release RMW. The owner alone
// destroys/reclaims after the returned previous count of one.
class alignas(8) strong_count {
    static_assert(sizeof(unsigned long)==8 && alignof(unsigned long)==8);
    unsigned long value_;
public:
    static constexpr unsigned long maximum=static_cast<unsigned long>(__LONG_MAX__);
    explicit constexpr strong_count(unsigned long initial=1) noexcept : value_(initial) {
        if(initial>maximum)__builtin_trap();
    }
    strong_count(const strong_count&)=delete;
    strong_count& operator=(const strong_count&)=delete;
    unsigned long count() const noexcept {
        return __atomic_load_n(&value_,__ATOMIC_RELAXED);
    }
    bool try_retain() noexcept {
        auto observed=__atomic_load_n(&value_,__ATOMIC_RELAXED);
        while(observed && observed<maximum) {
            if(__atomic_compare_exchange_n(&value_,&observed,observed+1,false,
                                           __ATOMIC_ACQUIRE,__ATOMIC_RELAXED))
                return true;
            // The failed CAS supplies the current observed count.
        }
        return false;
    }
    unsigned long release_one() noexcept {
        // Each live distinct handle contributes exactly one strong slot.
        // A zero previous value is an invalid caller/lifetime violation,
        // never a recoverable ownership operation.
        const auto previous=__atomic_fetch_sub(&value_,1UL,__ATOMIC_ACQ_REL);
        if(!previous || previous>maximum)__builtin_trap();
        return previous;
    }
};
static_assert(sizeof(strong_count)==8 && alignof(strong_count)==8);
}
