// SPDX-License-Identifier: Apache-2.0
#include <latch>
#include <thread>
#include <semaphore>
#include <atomic>
#include <chrono>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
constinit std::latch initially_open(0);
static_assert(std::latch::max()==__PTRDIFF_MAX__);
static_assert(!std::is_copy_constructible_v<std::latch>);
int main(){
    expect(initially_open.try_wait());initially_open.wait();initially_open.count_down(0);
    initially_open.arrive_and_wait(0);
    std::latch wide(std::latch::max());
    wide.count_down(std::latch::max()-1);
    expect(!wide.try_wait());wide.count_down(0);expect(!wide.try_wait());
    wide.count_down();expect(wide.try_wait());wide.wait();
    constexpr int writers=4;
    std::latch published(writers),start(1);
    int values[writers]={};
    std::thread producers[writers];
    for(int lane=0;lane<writers;++lane)producers[lane]=std::thread([&,lane]{
        start.wait();values[lane]=lane+1;published.count_down();
    });
    expect(!published.try_wait());start.count_down();
    const std::latch& observation=published;observation.wait();
    expect(values[0]+values[1]+values[2]+values[3]==10);
    for(auto& worker:producers)worker.join();
    std::latch complete(2),waiting(3);
    std::binary_semaphore returned(0);
    std::thread waiters[3];
    for(auto& worker:waiters)worker=std::thread([&]{waiting.count_down();complete.wait();returned.release();});
    waiting.wait();complete.count_down();
    expect(!complete.try_wait() && !returned.try_acquire_for(1ms));
    complete.count_down();
    for(int i=0;i<3;++i)returned.acquire();
    for(auto& worker:waiters)worker.join();
    std::latch unchanged(1);
    std::binary_semaphore entered(0),done(0);
    std::thread zero_arrival([&]{entered.release();unchanged.arrive_and_wait(0);done.release();});
    entered.acquire();expect(!unchanged.try_wait());
    unchanged.count_down();done.acquire();zero_arrival.join();
    std::latch weighted(3);
    std::thread partner([&]{weighted.arrive_and_wait(2);});
    weighted.arrive_and_wait();partner.join();expect(weighted.try_wait());
    return finish();
}
