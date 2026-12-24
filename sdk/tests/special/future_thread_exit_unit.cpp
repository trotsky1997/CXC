// SPDX-License-Identifier: Apache-2.0
#include <future>
#include <thread>
#include <semaphore>
#include <atomic>
#include <chrono>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
struct ExitMark{
    std::atomic<bool>* destroyed;
    ~ExitMark(){destroyed->store(true,std::memory_order_release);}
};
int main(){
    std::promise<int> provider;
    auto value=provider.get_future();
    std::atomic<bool> tls_destroyed=false;
    std::binary_semaphore stored(0),leave(0);
    std::thread worker([provider=std::move(provider),&tls_destroyed,&stored,&leave]()mutable{
        thread_local ExitMark mark{&tls_destroyed};
        static_cast<void>(mark);
        provider.set_value_at_thread_exit(31);
        auto repeated=provider.try_set_value(99);
        if(repeated || repeated.error()!=std::future_errc::promise_already_satisfied)std::terminate();
        stored.release();leave.acquire();
    });
    stored.acquire();
    expect(value.wait_for(0ms)==std::future_status::timeout && !tls_destroyed.load(std::memory_order_acquire));
    leave.release();value.wait();
    expect(tls_destroyed.load(std::memory_order_acquire) && value.get()==31);
    worker.join();
    std::promise<void> completion;
    auto completed=completion.get_future();
    std::thread void_worker([completion=std::move(completion)]()mutable{completion.set_value_at_thread_exit();});
    completed.get();void_worker.join();
    int reference=7;
    std::promise<int&> borrowed;
    auto referred=borrowed.get_future();
    std::thread ref_worker([borrowed=std::move(borrowed),&reference]()mutable{borrowed.set_value_at_thread_exit(reference);});
    referred.get()=13;ref_worker.join();
    expect(reference==13);
    return finish();
}
