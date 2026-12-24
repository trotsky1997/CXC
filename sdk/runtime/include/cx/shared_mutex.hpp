// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/shared_mutex.hpp requires --runtime=freestanding"
#endif
#include <exception>
#include <utility>
#include "condition_variable.hpp"
namespace cx::detail{
class shared_mutex_state{
    std::mutex gate_;
    wait_queue changed_;
    unsigned readers_=0,waiting_writers_=0;
    bool writer_=false;
    static constexpr unsigned maximum_readers=~0u;
    bool exclusive_ready()const noexcept{return !writer_ && readers_==0;}
    bool shared_ready()const noexcept{return !writer_ && waiting_writers_==0 && readers_<maximum_readers;}
    struct writer_ticket{
        shared_mutex_state& owner;
        explicit writer_ticket(shared_mutex_state& value):owner(value){
            if(owner.waiting_writers_==~0u)std::terminate();++owner.waiting_writers_;
        }
        ~writer_ticket(){
            --owner.waiting_writers_;
            // A timed-out writer must reopen reader admission even while
            // pre-existing readers still own the mutex.
            if(!owner.writer_)notify(owner.changed_,true);
        }
    };
    template<class Wait>bool exclusive_timed(Wait&& wait){
        std::unique_lock guard(gate_);writer_ticket waiting(*this);
        auto ready=[this]{return exclusive_ready();};
        if(!std::forward<Wait>(wait)(guard,ready))return false;
        writer_=true;return true;
    }
    template<class Wait>bool shared_timed(Wait&& wait){
        std::unique_lock guard(gate_);auto ready=[this]{return shared_ready();};
        if(!std::forward<Wait>(wait)(guard,ready))return false;
        ++readers_;return true;
    }
public:
    shared_mutex_state()noexcept=default;
    shared_mutex_state(const shared_mutex_state&)=delete;
    shared_mutex_state& operator=(const shared_mutex_state&)=delete;
    void lock(){
        std::unique_lock guard(gate_);writer_ticket waiting(*this);
        while(!exclusive_ready())sleep_on(changed_,guard,&gate_);
        writer_=true;
    }
    bool try_lock()noexcept{
        std::unique_lock guard(gate_,std::try_to_lock);if(!guard.owns_lock() || !exclusive_ready())return false;writer_=true;return true;
    }
    void unlock()noexcept{
        std::unique_lock guard(gate_);if(!writer_)std::terminate();writer_=false;notify(changed_,true);
    }
    void lock_shared(){
        std::unique_lock guard(gate_);while(!shared_ready())sleep_on(changed_,guard,&gate_);++readers_;
    }
    bool try_lock_shared()noexcept{
        std::unique_lock guard(gate_,std::try_to_lock);if(!guard.owns_lock() || !shared_ready())return false;++readers_;return true;
    }
    void unlock_shared()noexcept{
        std::unique_lock guard(gate_);if(!readers_)std::terminate();
        const bool full=readers_==maximum_readers;--readers_;
        if(full || !readers_)notify(changed_,true);
    }
    template<class Rep,class Period>bool try_lock_for(const std::chrono::duration<Rep,Period>& duration){
        if(!(duration.count()>0))return try_lock();
        const auto timer=timer_for(duration);
        return exclusive_timed([&](auto& lock,auto& ready){return wait_predicate(changed_,lock,&gate_,timer,ready);});
    }
    template<class Clock,class Duration>bool try_lock_until(const std::chrono::time_point<Clock,Duration>& end){
        if(deadline_reached(end,Clock::now()))return try_lock();
        return exclusive_timed([&](auto& lock,auto& ready){return wait_until_predicate(changed_,lock,&gate_,end,ready);});
    }
    template<class Rep,class Period>bool try_lock_shared_for(const std::chrono::duration<Rep,Period>& duration){
        if(!(duration.count()>0))return try_lock_shared();
        const auto timer=timer_for(duration);
        return shared_timed([&](auto& lock,auto& ready){return wait_predicate(changed_,lock,&gate_,timer,ready);});
    }
    template<class Clock,class Duration>bool try_lock_shared_until(const std::chrono::time_point<Clock,Duration>& end){
        if(deadline_reached(end,Clock::now()))return try_lock_shared();
        return shared_timed([&](auto& lock,auto& ready){return wait_until_predicate(changed_,lock,&gate_,end,ready);});
    }
};
}
namespace std{
class shared_mutex{
    cx::detail::shared_mutex_state state_;
public:
    shared_mutex()noexcept=default;
    shared_mutex(const shared_mutex&)=delete;
    shared_mutex& operator=(const shared_mutex&)=delete;
    void lock(){state_.lock();}
    bool try_lock()noexcept{return state_.try_lock();}
    void unlock()noexcept{state_.unlock();}
    void lock_shared(){state_.lock_shared();}
    bool try_lock_shared()noexcept{return state_.try_lock_shared();}
    void unlock_shared()noexcept{state_.unlock_shared();}
};
class shared_timed_mutex{
    cx::detail::shared_mutex_state state_;
public:
    shared_timed_mutex()noexcept=default;
    shared_timed_mutex(const shared_timed_mutex&)=delete;
    shared_timed_mutex& operator=(const shared_timed_mutex&)=delete;
    void lock(){state_.lock();}
    bool try_lock()noexcept{return state_.try_lock();}
    void unlock()noexcept{state_.unlock();}
    void lock_shared(){state_.lock_shared();}
    bool try_lock_shared()noexcept{return state_.try_lock_shared();}
    void unlock_shared()noexcept{state_.unlock_shared();}
    template<class Rep,class Period>bool try_lock_for(const chrono::duration<Rep,Period>& duration){return state_.try_lock_for(duration);}
    template<class Clock,class Duration>bool try_lock_until(const chrono::time_point<Clock,Duration>& end){return state_.try_lock_until(end);}
    template<class Rep,class Period>bool try_lock_shared_for(const chrono::duration<Rep,Period>& duration){return state_.try_lock_shared_for(duration);}
    template<class Clock,class Duration>bool try_lock_shared_until(const chrono::time_point<Clock,Duration>& end){return state_.try_lock_shared_until(end);}
};
template<class M>class shared_lock{
    M* mutex_=nullptr;bool locked_=false;
    void require_unlocked()const{if(!mutex_ || locked_)terminate();}
public:
    using mutex_type=M;
    constexpr shared_lock()noexcept=default;
    explicit shared_lock(M& m):mutex_(&m){lock();}
    shared_lock(M& m,defer_lock_t)noexcept:mutex_(&m){}
    shared_lock(M& m,try_to_lock_t):mutex_(&m),locked_(m.try_lock_shared()){}
    shared_lock(M& m,adopt_lock_t)noexcept:mutex_(&m),locked_(true){}
    template<class Rep,class Period>shared_lock(M& m,const chrono::duration<Rep,Period>& duration)
        :mutex_(&m),locked_(m.try_lock_shared_for(duration)){}
    template<class Clock,class Duration>shared_lock(M& m,const chrono::time_point<Clock,Duration>& end)
        :mutex_(&m),locked_(m.try_lock_shared_until(end)){}
    shared_lock(const shared_lock&)=delete;
    shared_lock& operator=(const shared_lock&)=delete;
    shared_lock(shared_lock&& other)noexcept:mutex_(exchange(other.mutex_,nullptr)),locked_(exchange(other.locked_,false)){}
    shared_lock& operator=(shared_lock&& other)noexcept{
        if(this!=&other){if(locked_)mutex_->unlock_shared();mutex_=exchange(other.mutex_,nullptr);locked_=exchange(other.locked_,false);}
        return *this;
    }
    ~shared_lock(){if(locked_)mutex_->unlock_shared();}
    void lock(){require_unlocked();mutex_->lock_shared();locked_=true;}
    bool try_lock(){require_unlocked();return locked_=mutex_->try_lock_shared();}
    template<class Rep,class Period>bool try_lock_for(const chrono::duration<Rep,Period>& duration){
        require_unlocked();return locked_=mutex_->try_lock_shared_for(duration);
    }
    template<class Clock,class Duration>bool try_lock_until(const chrono::time_point<Clock,Duration>& end){
        require_unlocked();return locked_=mutex_->try_lock_shared_until(end);
    }
    void unlock(){if(!mutex_ || !locked_)terminate();mutex_->unlock_shared();locked_=false;}
    void swap(shared_lock& other)noexcept{std::swap(mutex_,other.mutex_);std::swap(locked_,other.locked_);}
    M* release()noexcept{locked_=false;return exchange(mutex_,nullptr);}
    M* mutex()const noexcept{return mutex_;}
    bool owns_lock()const noexcept{return locked_;}
    explicit operator bool()const noexcept{return locked_;}
};
template<class M>void swap(shared_lock<M>& a,shared_lock<M>& b)noexcept{a.swap(b);}
}
#ifndef __cpp_lib_shared_mutex
#define __cpp_lib_shared_mutex 201505L
#endif
#ifndef __cpp_lib_shared_timed_mutex
#define __cpp_lib_shared_timed_mutex 201402L
#endif
