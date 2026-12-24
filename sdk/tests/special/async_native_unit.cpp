// SPDX-License-Identifier: Apache-2.0
#include <future>
#include <thread>
#include <semaphore>
#include <atomic>
#include <memory>
#include <chrono>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
struct AsyncTLSWait{
    std::binary_semaphore* entered;
    std::binary_semaphore* leave;
    std::atomic<bool>* destroyed;
    ~AsyncTLSWait(){entered->release();leave->acquire();destroyed->store(true,std::memory_order_release);}
};
struct AsyncImmovable{
    int value;
    explicit AsyncImmovable(int n):value(n){}
    AsyncImmovable(const AsyncImmovable&)=delete;
    AsyncImmovable(AsyncImmovable&&)=delete;
};
int main(){
    const auto caller=std::this_thread::get_id();
    auto native=std::async(std::launch::async,[caller]{return std::this_thread::get_id()!=caller;});
    expect(native.get());
    std::binary_semaphore entered(0),leave(0);
    auto blocked=std::async(std::launch::async,[&]{entered.release();leave.acquire();return 23;});
    entered.acquire();
    expect(blocked.wait_for(1ms)==std::future_status::timeout);
    expect(blocked.wait_until(std::chrono::steady_clock::now())==std::future_status::timeout);
    leave.release();blocked.wait();
    expect(blocked.valid() && blocked.wait_for(0ms)==std::future_status::ready && blocked.get()==23);
    std::binary_semaphore tls_entered(0),tls_leave(0);
    std::atomic<bool> tls_destroyed=false;
    auto cleanup=std::async(std::launch::async,[&]{
        thread_local AsyncTLSWait marker{&tls_entered,&tls_leave,&tls_destroyed};
        static_cast<void>(marker);return 31;
    });
    tls_entered.acquire();
    // The value has been returned, but the actual native thread is in TLS cleanup.
    expect(cleanup.wait_for(1ms)==std::future_status::timeout);
    expect(!tls_destroyed.load(std::memory_order_acquire));
    tls_leave.release();cleanup.wait();
    expect(tls_destroyed.load(std::memory_order_acquire) && cleanup.get()==31);
    auto ownership=std::async(std::launch::async,
        [](std::unique_ptr<int> value){*value+=1;return value;},std::unique_ptr<int>(new int(16)));
    expect(*ownership.get()==17);
    auto fixed=std::async(std::launch::async,[]{return AsyncImmovable(37);}).share();
    expect(fixed.get().value==37);
    int reference=1;
    auto borrowed=std::async(std::launch::async,[](int& n)->int&{return n;},std::ref(reference));
    borrowed.get()=3;expect(reference==3);
    auto completion=std::async(std::launch::async,[]{});
    completion.get();
    auto chosen=std::async([]{return 41;});
    expect(chosen.get()==41);
    auto combined=std::async(std::launch::async|std::launch::deferred,[]{return 43;});
    expect(combined.get()==43);
    return finish();
}
