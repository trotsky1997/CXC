// SPDX-License-Identifier: Apache-2.0
#pragma once

namespace cx::rt::native_shared_detail {
// Atomic LP64 reference counter for a shared control block. The caller
// keeps the block alive across each operation. A relaxed count is
// observational only. An acquire CAS may retain a nonzero count, never
// resurrect a zero count. The last release sees prior owner effects.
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
        // Each live distinct handle contributes exactly one slot.
        // A zero previous value is an invalid caller/lifetime violation,
        // never a recoverable ownership operation.
        const auto previous=__atomic_fetch_sub(&value_,1UL,__ATOMIC_ACQ_REL);
        if(!previous || previous>maximum)__builtin_trap();
        return previous;
    }
};
static_assert(sizeof(strong_count)==8 && alignof(strong_count)==8);

struct control {
    using action=void (*)(control*) noexcept;
    strong_count strong;
    // One implicit observer belongs to the group of live strong owners.
    // Keep it until destruction completes. An embedded weak_ptr may itself
    // drop the final explicit observer during the object's destructor.
    strong_count observers;
    action dispose;
    action reclaim;
    control(action destroy,action free) noexcept : dispose(destroy),reclaim(free) {}
    void observe() noexcept {
        if(!observers.try_retain())__builtin_trap();
    }
    void unobserve() noexcept {
        if(observers.release_one()==1)reclaim(this);
    }
    void release() noexcept {
        if(strong.release_one()==1){
            dispose(this);
            unobserve();
        }
    }
};
}
