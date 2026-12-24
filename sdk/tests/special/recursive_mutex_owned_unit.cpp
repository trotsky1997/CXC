// SPDX-License-Identifier: Apache-2.0
#include <mutex>
#include <condition_variable>
#include <thread>
#include <semaphore>
#include <chrono>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
constinit std::recursive_mutex initialized_recursive;
static_assert(std::is_standard_layout_v<std::recursive_mutex>);
static_assert(!std::is_copy_constructible_v<std::recursive_mutex>);
int main(){
    std::recursive_mutex mutex;
    mutex.lock();mutex.lock();expect(mutex.try_lock());
    bool acquired[4]={};
    int payload=0;
    std::binary_semaphore attempt(0),done(0);
    std::thread challenger([&]{
        for(int i=0;i<4;++i){
            attempt.acquire();acquired[i]=mutex.try_lock();
            if(acquired[i]){payload=42;mutex.unlock();}
            done.release();
        }
    });
    for(int i=0;i<3;++i){
        attempt.release();done.acquire();expect(!acquired[i]);
        mutex.unlock();
    }
    attempt.release();done.acquire();challenger.join();
    expect(acquired[3] && payload==42);
    {
        std::lock_guard first(mutex);
        {std::lock_guard second(mutex);expect(mutex.try_lock());mutex.unlock();}
    }
    expect(mutex.try_lock());mutex.unlock();
    std::binary_semaphore entered(0),returned(0);
    mutex.lock();mutex.lock();
    std::thread blocked([&]{entered.release();mutex.lock();returned.release();mutex.unlock();});
    entered.acquire();mutex.unlock();
    const bool early=returned.try_acquire_for(1ms);expect(!early);
    mutex.unlock();if(!early)returned.acquire();blocked.join();
    std::condition_variable_any changed;
    bool ready=false;
    std::unique_lock<std::recursive_mutex> lock(mutex);
    std::thread notifier([&]{std::lock_guard guard(mutex);ready=true;changed.notify_all();});
    changed.wait(lock,[&]{return ready;});
    expect(ready);lock.unlock();notifier.join();
    expect(initialized_recursive.try_lock());initialized_recursive.unlock();
    return finish();
}
