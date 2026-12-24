// SPDX-License-Identifier: Apache-2.0
#include <future>
#include <thread>
#include <semaphore>
#include <atomic>
#include <chrono>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
struct TaskExitMark{
    std::atomic<bool>* destroyed;
    ~TaskExitMark(){destroyed->store(true,std::memory_order_release);}
};
int main(){
    std::packaged_task<int(int)> task([calls=0](int value)mutable{return value+(++calls);});
    auto result=task.get_future();
    std::atomic<bool> tls_destroyed=false;
    std::binary_semaphore stored(0),leave(0);
    std::thread worker([task=std::move(task),&stored,&leave,&tls_destroyed]()mutable{
        thread_local TaskExitMark mark{&tls_destroyed};
        static_cast<void>(mark);
        task.make_ready_at_thread_exit(30);
        auto duplicate=task.try_invoke(99);
        if(duplicate || duplicate.error()!=std::future_errc::promise_already_satisfied)std::terminate();
        // Reset abandons only the old producer handle. The reserved result and
        // its callback must remain alive while a new generation executes.
        task.reset();
        auto fresh=task.get_future();task(40);
        if(fresh.get()!=42)std::terminate();
        stored.release();leave.acquire();
    });
    expect(!task.valid());
    stored.acquire();
    expect(result.wait_for(0ms)==std::future_status::timeout && !tls_destroyed.load(std::memory_order_acquire));
    leave.release();result.wait();
    expect(tls_destroyed.load(std::memory_order_acquire) && result.get()==31);
    worker.join();
    std::packaged_task<void()> completion([]{});
    auto done=completion.get_future();
    std::thread void_worker([completion=std::move(completion)]()mutable{completion.make_ready_at_thread_exit();});
    done.get();void_worker.join();
    int value=5;
    std::packaged_task<int&()> reference([&]()->int&{return value;});
    auto borrowed=reference.get_future();
    std::thread ref_worker([reference=std::move(reference)]()mutable{
        auto delivered=reference.try_make_ready_at_thread_exit();
        if(!delivered)std::terminate();
    });
    borrowed.get()=8;ref_worker.join();expect(value==8);
    return finish();
}
