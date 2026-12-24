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
struct Relocated{
    int* moves;
    int* calls;
    std::unique_ptr<int> value;
    Relocated(int& m,int& c):moves(&m),calls(&c),value(new int(40)){}
    Relocated(const Relocated&)=delete;
    Relocated(Relocated&& other)noexcept
        :moves(other.moves),calls(other.calls),value(std::move(other.value)){++*moves;}
    int operator()()&{++*calls;return ++*value;}
};
int main(){
    int moves=0,calls=0;
    std::packaged_task<int()> reusable(Relocated(moves,calls));
    const int initial_moves=moves;
    auto abandoned=reusable.get_future();
    reusable.reset();
    expect(moves==initial_moves+1 && calls==0);
    auto broken=abandoned.try_get();
    expect(!broken && broken.error()==std::future_errc::broken_promise);
    auto first=reusable.get_future();reusable();
    auto duplicate=reusable.try_invoke();
    expect(!duplicate && duplicate.error()==std::future_errc::promise_already_satisfied && calls==1);
    reusable.reset();
    auto second=reusable.get_future();reusable();
    expect(first.get()==41 && second.get()==42 && calls==2 && moves==initial_moves+2);
    std::future<int> destroyed;
    {
        std::packaged_task<int()> scoped([]{return 5;});
        destroyed=scoped.get_future();
    }
    auto destruction=destroyed.try_get();
    expect(!destruction && destruction.error()==std::future_errc::broken_promise);
    std::packaged_task<int()> overwritten([]{return 1;}),replacement([]{return 2;});
    auto old=overwritten.get_future(),current=replacement.get_future();
    overwritten=std::move(replacement);
    expect(overwritten.valid() && !replacement.valid());
    auto old_error=old.try_get();
    expect(!old_error && old_error.error()==std::future_errc::broken_promise);
    overwritten();expect(current.get()==2);
    auto from_empty=replacement.try_invoke();
    expect(!from_empty && from_empty.error()==std::future_errc::no_state);
    std::packaged_task<int()> left([]{return 3;}),right([]{return 4;});
    auto left_value=left.get_future(),right_value=right.get_future();
    std::swap(left,right);left();right();
    expect(left_value.get()==3 && right_value.get()==4);
    std::atomic<int> invocations=0;
    std::binary_semaphore entered(0),release(0);
    std::packaged_task<int(int)> blocked([&](int n){
        invocations.fetch_add(1,std::memory_order_relaxed);
        entered.release();release.acquire();return n;
    });
    cx::future::result<void> winner;
    std::thread worker([&]{winner=blocked.try_invoke(7);});
    entered.acquire();
    // get_future is allowed while the stored callable is running.
    auto pending=blocked.get_future();
    auto repeated=blocked.try_invoke(9);
    auto repeated_exit=blocked.try_make_ready_at_thread_exit(10);
    expect(!repeated && repeated.error()==std::future_errc::promise_already_satisfied);
    expect(!repeated_exit && repeated_exit.error()==std::future_errc::promise_already_satisfied);
    expect(pending.wait_for(0ms)==std::future_status::timeout);
    release.release();worker.join();
    expect(bool(winner) && invocations.load(std::memory_order_relaxed)==1 && pending.get()==7);
    return finish();
}
