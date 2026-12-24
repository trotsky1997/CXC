// SPDX-License-Identifier: Apache-2.0
#include <stop_token>
#include <thread>
#include <functional>
#include <memory>
#include <latch>
#include <semaphore>
#include <atomic>
#include <chrono>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
using Callback=std::stop_callback<std::function<void()>>;
int main(){
    std::stop_source source;
    std::binary_semaphore entered(0),leave(0),destroying(0),destroyed(0);
    std::atomic<bool> returned=false,observed=false;
    auto callback=std::unique_ptr<Callback>(new Callback(source.get_token(),std::function<void()>([&]{
        entered.release();leave.acquire();returned.store(true,std::memory_order_release);
    })));
    std::thread requester([&]{source.request_stop();});
    entered.acquire();
    std::thread remover([callback=std::move(callback),&destroying,&destroyed,&returned,&observed]()mutable{
        destroying.release();callback.reset();
        observed.store(returned.load(std::memory_order_acquire),std::memory_order_release);destroyed.release();
    });
    destroying.acquire();
    const bool early=destroyed.try_acquire_for(1ms);expect(!early);
    leave.release();if(!early)destroyed.acquire();
    remover.join();requester.join();
    expect(observed.load(std::memory_order_acquire));
    std::stop_source independent;
    std::binary_semaphore active(0),finish(0),unregistered(0);
    auto passive=std::unique_ptr<Callback>(new Callback(independent.get_token(),std::function<void()>([]{})));
    std::stop_callback blocked(independent.get_token(),[&]()noexcept{active.release();finish.acquire();});
    std::thread requesting([&]{independent.request_stop();});
    active.acquire();
    std::thread deregister([passive=std::move(passive),&unregistered]()mutable{passive.reset();unregistered.release();});
    const bool own_only=unregistered.try_acquire_for(1s);expect(own_only);
    finish.release();if(!own_only)unregistered.acquire();
    deregister.join();requesting.join();
    constexpr int count=6;
    std::stop_source racing;
    std::latch start(count+1),constructed(count),release(1);
    std::atomic<int> invocations[count]={};
    std::thread registrars[count];
    for(int i=0;i<count;++i)registrars[i]=std::thread([&,i]{
        start.arrive_and_wait();
        std::stop_callback registered(racing.get_token(),[&,i]()noexcept{
            invocations[i].fetch_add(1,std::memory_order_relaxed);
        });
        constructed.count_down();release.wait();
    });
    start.arrive_and_wait();expect(racing.request_stop());
    constructed.wait();release.count_down();
    for(int i=0;i<count;++i){registrars[i].join();expect(invocations[i].load(std::memory_order_relaxed)==1);}
    return finish();
}
