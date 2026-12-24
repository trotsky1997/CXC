// SPDX-License-Identifier: Apache-2.0
#include <future>
#include <thread>
#include <semaphore>
#include <atomic>
#include <chrono>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
int main(){
    std::binary_semaphore entered(0),leave(0),releasing(0),released(0);
    std::atomic<bool> complete=false,observed=false;
    auto value=std::async(std::launch::async,[&]{
        entered.release();leave.acquire();complete.store(true,std::memory_order_release);return 5;
    });
    entered.acquire();
    std::thread dropper([value=std::move(value),&releasing,&released,&complete,&observed]()mutable{
        releasing.release();
        value={};
        observed.store(complete.load(std::memory_order_acquire),std::memory_order_release);
        released.release();
    });
    expect(!value.valid());
    releasing.acquire();
    const bool returned_early=released.try_acquire_for(1ms);
    expect(!returned_early);
    leave.release();
    if(!returned_early)released.acquire();
    dropper.join();
    expect(complete.load(std::memory_order_acquire) && observed.load(std::memory_order_acquire));
    std::binary_semaphore shared_entered(0),shared_leave(0),nonlast_dropped(0),last_releasing(0),last_released(0);
    std::atomic<bool> shared_complete=false,last_observed=false;
    auto shared=std::async(std::launch::async,[&]{
        shared_entered.release();shared_leave.acquire();shared_complete.store(true,std::memory_order_release);return 7;
    }).share();
    shared_entered.acquire();
    auto extra=shared;
    std::thread nonlast([extra=std::move(extra),&nonlast_dropped]()mutable{extra={};nonlast_dropped.release();});
    const bool nonlast_returned=nonlast_dropped.try_acquire_for(1s);
    expect(nonlast_returned);
    if(!nonlast_returned){
        shared_leave.release();nonlast.join();shared.wait();return finish();
    }
    nonlast.join();
    std::thread last([shared=std::move(shared),&last_releasing,&last_released,&shared_complete,&last_observed]()mutable{
        last_releasing.release();
        shared={};
        last_observed.store(shared_complete.load(std::memory_order_acquire),std::memory_order_release);
        last_released.release();
    });
    expect(!shared.valid());
    last_releasing.acquire();
    const bool shared_early=last_released.try_acquire_for(1ms);
    expect(!shared_early);
    shared_leave.release();
    if(!shared_early)last_released.acquire();
    last.join();
    expect(shared_complete.load(std::memory_order_acquire) && last_observed.load(std::memory_order_acquire));
    return finish();
}
