// SPDX-License-Identifier: Apache-2.0
#include <mutex>
#include <thread>
#include <semaphore>
#include <chrono>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
static_assert(std::is_standard_layout_v<std::recursive_timed_mutex>);
static_assert(!std::is_copy_constructible_v<std::recursive_timed_mutex>);
int main(){
    std::recursive_timed_mutex mutex;
    mutex.lock();mutex.lock();
    expect(mutex.try_lock_for(0ns));
    expect(mutex.try_lock_until(std::chrono::steady_clock::now()));
    bool acquired[3]={};
    std::binary_semaphore attempt(0),done(0);
    int payload=0;
    std::thread challenger([&]{
        for(int i=0;i<3;++i){
            attempt.acquire();
            acquired[i]=i==2?mutex.try_lock_until(std::chrono::steady_clock::now()+1s):mutex.try_lock_for(1ms);
            if(acquired[i]){payload=13;mutex.unlock();}
            done.release();
        }
    });
    attempt.release();done.acquire();expect(!acquired[0]);
    mutex.unlock();mutex.unlock();mutex.unlock();
    attempt.release();done.acquire();expect(!acquired[1]);
    mutex.unlock();
    attempt.release();done.acquire();challenger.join();
    expect(acquired[2] && payload==13);
    mutex.lock();
    {
        std::unique_lock<std::recursive_timed_mutex> nested(mutex,-1ns);
        expect(nested.owns_lock());
    }
    mutex.unlock();
    std::unique_lock<std::recursive_timed_mutex> fresh(mutex,std::chrono::steady_clock::now());
    expect(fresh.owns_lock());fresh.unlock();
    return finish();
}
