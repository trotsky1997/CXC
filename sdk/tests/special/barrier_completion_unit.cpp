// SPDX-License-Identifier: Apache-2.0
#include <barrier>
#include <latch>
#include <thread>
#include <functional>
#include <memory>
#include <atomic>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
struct OwnedCompletion{
    std::unique_ptr<int> count;
    int* published;
    int* destroyed;
    OwnedCompletion(int& result,int& releases):count(new int(0)),published(&result),destroyed(&releases){}
    OwnedCompletion(OwnedCompletion&&)noexcept=default;
    OwnedCompletion(const OwnedCompletion&)=delete;
    ~OwnedCompletion(){if(count)++*destroyed;}
    void operator()()noexcept{*published=++*count;}
};
int main(){
    int observed=0,released=0;
    {
        std::barrier owned(1,OwnedCompletion(observed,released));
        owned.arrive_and_wait();owned.arrive_and_wait();
        expect(observed==2 && released==0);
    }
    expect(released==1);
    std::function<void()> wait_previous;
    int callbacks=0;
    std::barrier reentrant(1,[&]()noexcept{++callbacks;if(wait_previous)wait_previous();});
    auto previous=reentrant.arrive();
    wait_previous=[&]{reentrant.wait(std::move(previous));};
    auto current=reentrant.arrive();reentrant.wait(std::move(current));
    expect(callbacks==2);
    std::atomic<int> phases=0;
    std::barrier drop(3,[&]()noexcept{phases.fetch_add(1,std::memory_order_relaxed);});
    std::latch ready(3);
    std::thread leaving([&]{ready.count_down();ready.wait();drop.arrive_and_drop();});
    std::thread survivor([&]{
        ready.count_down();ready.wait();
        for(int i=0;i<4;++i)drop.arrive_and_wait();
    });
    ready.count_down();ready.wait();
    for(int i=0;i<4;++i)drop.arrive_and_wait();
    leaving.join();survivor.join();
    expect(phases.load(std::memory_order_relaxed)==4);
    const auto caller=std::this_thread::get_id();
    std::thread::id completing_thread;
    std::barrier native_completion(2,[&]()noexcept{completing_thread=std::this_thread::get_id();});
    auto before=native_completion.arrive();
    std::thread completer([&]{native_completion.arrive_and_wait();});
    native_completion.wait(std::move(before));completer.join();
    expect(completing_thread!=caller);
    return finish();
}
