// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/future_execution.hpp requires the freestanding SDK"
#endif
#include "condition_variable.hpp"
#include "freestanding.hpp"
namespace cx::detail::future{
// Only asynchronous return objects own this token. The worker owns the result
// state, not this token, so the last future release can join a still-live worker.
class native_completion{
    mutable std::mutex gate_;
    mutable std::condition_variable changed_;
    mutable void* worker_=nullptr;
    mutable bool busy_=false;
public:
    native_completion()noexcept=default;
    native_completion(const native_completion&)=delete;
    native_completion& operator=(const native_completion&)=delete;
    ~native_completion(){wait();}
    void attach(void* worker)noexcept{
        std::lock_guard lock(gate_);
        if(!worker || worker_ || busy_)std::terminate();
        worker_=worker;
    }
    void wait()const noexcept{
        std::unique_lock lock(gate_);
        changed_.wait(lock,[this]{return !busy_;});
        if(!worker_)return;
        auto* worker=worker_;busy_=true;lock.unlock();
        if(!cxcrt_join(worker))std::terminate();
        lock.lock();worker_=nullptr;busy_=false;changed_.notify_all();
    }
    bool wait_until(cx::detail::ticks end)const noexcept{
        std::unique_lock lock(gate_);
        while(busy_){
            const auto now=cx::detail::monotonic_ns();
            if(now>=end)return false;
            changed_.wait_for(lock,std::chrono::nanoseconds(end-now),[this]{return !busy_;});
        }
        if(!worker_)return true;
        auto* worker=worker_;busy_=true;lock.unlock();
        const int outcome=cxcrt_worker_wait_until(worker,end);
        if(outcome<0 || (outcome==1 && !cxcrt_join(worker)))std::terminate();
        lock.lock();
        if(outcome==1)worker_=nullptr;
        busy_=false;changed_.notify_all();
        return outcome==1;
    }
};
struct async_access;
}
