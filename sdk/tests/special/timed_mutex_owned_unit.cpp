// SPDX-License-Identifier: Apache-2.0
#include <mutex>
#include <thread>
#include <latch>
#include <semaphore>
#include <chrono>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
constinit std::timed_mutex initialized_timed;
static_assert(std::is_standard_layout_v<std::timed_mutex>);
static_assert(!std::is_copy_constructible_v<std::timed_mutex>);
static_assert(!std::is_move_constructible_v<std::timed_mutex>);
int main(){
    expect(initialized_timed.try_lock());initialized_timed.unlock();
    expect(initialized_timed.try_lock_for(0ns));initialized_timed.unlock();
    expect(initialized_timed.try_lock_for(-1ns));initialized_timed.unlock();
    expect(initialized_timed.try_lock_until(std::chrono::steady_clock::now()));initialized_timed.unlock();
    std::timed_mutex mutex;
    std::binary_semaphore held(0),leave(0);
    int payload=0;
    std::thread owner([&]{mutex.lock();payload=21;held.release();leave.acquire();payload=42;mutex.unlock();});
    held.acquire();
    expect(!mutex.try_lock() && !mutex.try_lock_for(0ns));
    expect(!mutex.try_lock_for(1ms));
    expect(!mutex.try_lock_until(std::chrono::steady_clock::now()));
    std::unique_lock<std::timed_mutex> waiting(mutex,1ms);
    expect(!waiting.owns_lock() && waiting.mutex()==&mutex);
    leave.release();
    expect(waiting.try_lock_until(std::chrono::steady_clock::now()+1s));
    expect(waiting.owns_lock() && payload==42);
    waiting.unlock();owner.join();
    std::unique_lock<std::timed_mutex> immediate(mutex,std::chrono::steady_clock::now());
    expect(immediate.owns_lock());immediate.unlock();
    std::latch ready(3);
    std::thread contenders[3];
    int arrivals=0;
    mutex.lock();
    for(auto& contender:contenders)contender=std::thread([&]{
        ready.count_down();std::lock_guard lock(mutex);++arrivals;
    });
    ready.wait();mutex.unlock();
    for(auto& contender:contenders)contender.join();
    expect(arrivals==3);
    return finish();
}
