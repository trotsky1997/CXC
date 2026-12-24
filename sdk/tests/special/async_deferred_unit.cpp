// SPDX-License-Identifier: Apache-2.0
#include <future>
#include <thread>
#include <latch>
#include <semaphore>
#include <atomic>
#include <memory>
#include <chrono>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
struct AsyncRvalueOnly{
    std::unique_ptr<int> value;
    explicit AsyncRvalueOnly(int n):value(new int(n)){}
    AsyncRvalueOnly(AsyncRvalueOnly&&)noexcept=default;
    AsyncRvalueOnly(const AsyncRvalueOnly&)=delete;
    int operator()()&&{return *value;}
    int operator()() & =delete;
};
struct DeferredResource{
    std::atomic<int>* destroyed;
    ~DeferredResource(){destroyed->fetch_add(1,std::memory_order_relaxed);}
};
struct AsyncCounter{int value;int add(int n){return value+=n;}};
int main(){
    int calls=0;
    const auto caller=std::this_thread::get_id();
    std::thread::id executor;
    int input=5;
    auto value=std::async(std::launch::deferred,[&](int n){++calls;executor=std::this_thread::get_id();return n;},input);
    input=9;
    expect(value.wait_for(0ms)==std::future_status::deferred);
    expect(value.wait_until(std::chrono::steady_clock::now())==std::future_status::deferred && calls==0);
    value.wait();
    expect(value.valid() && calls==1 && executor==caller && value.get()==5);
    auto rvalue=std::async(std::launch::deferred,AsyncRvalueOnly(17));
    expect(rvalue.get()==17);
    int reference=3;
    auto borrowed=std::async(std::launch::deferred,[](int& n)->int&{return n;},std::ref(reference));
    borrowed.get()=11;expect(reference==11);
    AsyncCounter object{4};
    auto member=std::async(std::launch::deferred,&AsyncCounter::add,std::ref(object),2);
    expect(member.get()==6 && object.value==6);
    auto done=std::async(std::launch::deferred,[&]{++calls;});
    done.get();expect(calls==2);
    std::atomic<int> abandoned_calls=0,destroyed=0;
    {
        auto unused=std::async(std::launch::deferred,
            [owned=std::unique_ptr<DeferredResource>(new DeferredResource{&destroyed}),&abandoned_calls]{
                static_cast<void>(owned);abandoned_calls.fetch_add(1,std::memory_order_relaxed);
            }).share();
        auto copy=unused;
        expect(copy.wait_for(1ms)==std::future_status::deferred);
    }
    expect(abandoned_calls.load(std::memory_order_relaxed)==0 && destroyed.load(std::memory_order_relaxed)==1);
    std::atomic<int> shared_calls=0;
    std::thread::id left_id,right_id,shared_executor;
    auto shared=std::async(std::launch::deferred,[&]{
        shared_calls.fetch_add(1,std::memory_order_relaxed);shared_executor=std::this_thread::get_id();return 23;
    }).share();
    std::latch start(3);
    int left_result=0,right_result=0;
    std::thread left([&]{left_id=std::this_thread::get_id();start.arrive_and_wait();left_result=shared.get();});
    std::thread right([&]{right_id=std::this_thread::get_id();start.arrive_and_wait();right_result=shared.get();});
    start.arrive_and_wait();left.join();right.join();
    expect(left_result==23 && right_result==23 && shared_calls.load(std::memory_order_relaxed)==1);
    expect(shared_executor==left_id || shared_executor==right_id);
    std::binary_semaphore entered(0),leave(0);
    auto running=std::async(std::launch::deferred,[&]{entered.release();leave.acquire();return 29;}).share();
    std::thread waiter([&]{running.wait();});
    entered.acquire();
    expect(running.wait_for(0ms)==std::future_status::timeout);
    leave.release();waiter.join();
    expect(running.wait_for(0ms)==std::future_status::ready && running.get()==29);
    return finish();
}
