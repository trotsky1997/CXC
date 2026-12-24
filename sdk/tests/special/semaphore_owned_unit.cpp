// SPDX-License-Identifier: Apache-2.0
#include <semaphore>
#include <latch>
#include <thread>
#include <chrono>
#include <atomic>
#include <limits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
static_assert(std::counting_semaphore<>::max()>=__INT_MAX__);
static_assert(std::binary_semaphore::max()>=1);
int main(){
    std::counting_semaphore<4> permits(2);
    permits.acquire();expect(permits.try_acquire() && !permits.try_acquire());
    permits.release(0);expect(!permits.try_acquire());
    permits.release(3);
    expect(permits.try_acquire() && permits.try_acquire() && permits.try_acquire() && !permits.try_acquire());
    expect(!permits.try_acquire_for(0ms) && !permits.try_acquire_for(-1ms));
    expect(!permits.try_acquire_until(std::chrono::steady_clock::now()-1ns));
    expect(!permits.try_acquire_for(1ms));
    permits.release();
    expect(permits.try_acquire_for(-1ms));
    std::counting_semaphore<> full(std::counting_semaphore<>::max());
    expect(full.try_acquire());full.release();full.release(0);
    std::binary_semaphore ready(0),consumed(0);
    int payload=0;bool published=false;
    std::thread producer([&]{
        payload=42;ready.release();consumed.acquire();published=payload==84;
    });
    ready.acquire();expect(payload==42);payload=84;consumed.release();producer.join();expect(published);
    std::counting_semaphore<4> gate(0);
    std::latch waiting(2);
    std::atomic<unsigned> completed=0;
    auto worker=[&]{waiting.count_down();gate.acquire();completed.fetch_add(1,std::memory_order_relaxed);};
    std::thread first(worker),second(worker);
    waiting.wait();gate.release(2);first.join();second.join();
    expect(completed.load()==2 && !gate.try_acquire());
    std::binary_semaphore start(0),arrived(0);
    int value=0;
    std::thread timed_producer([&]{start.acquire();value=17;arrived.release();});
    const auto end=std::chrono::steady_clock::now()+1s;
    start.release();
    const bool acquired=arrived.try_acquire_until(end);
    timed_producer.join();
    expect(acquired && value==17);
    return finish();
}
