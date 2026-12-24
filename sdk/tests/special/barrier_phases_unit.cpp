// SPDX-License-Identifier: Apache-2.0
#include <barrier>
#include <thread>
#include <semaphore>
#include <atomic>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using Token=std::barrier<>::arrival_token;
static_assert(!std::is_copy_constructible_v<Token>);
static_assert(!std::is_copy_assignable_v<Token>);
static_assert(std::is_nothrow_move_constructible_v<Token>);
static_assert(std::is_nothrow_move_assignable_v<Token>);
constinit std::barrier<> never_used(0);
int main(){
    constexpr int lanes=3,rounds=5;
    int values[lanes]={},published=0,completions=0;
    std::atomic<int> failures=0;
    std::barrier stage(lanes,[&]()noexcept{
        published=values[0]+values[1]+values[2];++completions;
    });
    std::thread workers[lanes];
    for(int lane=0;lane<lanes;++lane)workers[lane]=std::thread([&,lane]{
        for(int round=1;round<=rounds;++round){
            values[lane]=round;
            stage.arrive_and_wait();
            if(published!=lanes*round)failures.fetch_add(1,std::memory_order_relaxed);
        }
    });
    for(auto& worker:workers)worker.join();
    expect(completions==rounds && failures.load(std::memory_order_relaxed)==0);
    int weighted_completions=0;
    std::barrier weighted(4,[&]()noexcept{++weighted_completions;});
    auto first=weighted.arrive(3);
    weighted.arrive_and_drop();weighted.wait(std::move(first));
    expect(weighted_completions==1);
    auto part=weighted.arrive(2);
    auto final=weighted.arrive();
    weighted.wait(std::move(part));weighted.wait(std::move(final));
    expect(weighted_completions==2);
    weighted.arrive_and_drop();weighted.arrive_and_drop();weighted.arrive_and_drop();
    expect(weighted_completions==3);
    std::barrier<> handoff(2);
    auto token=handoff.arrive();
    std::binary_semaphore entered(0),returned(0);
    std::thread waiter([token=std::move(token),&handoff,&entered,&returned]()mutable{
        entered.release();handoff.wait(std::move(token));returned.release();
    });
    entered.acquire();expect(!returned.try_acquire());
    auto last=handoff.arrive();handoff.wait(std::move(last));
    returned.acquire();waiter.join();
    std::barrier<> assignment(2);
    auto left=assignment.arrive();
    auto right=assignment.arrive();
    left=std::move(right);assignment.wait(std::move(left));
    std::barrier<> maximum(std::barrier<>::max());
    maximum.wait(maximum.arrive(std::barrier<>::max()));
    return finish();
}
