// SPDX-License-Identifier: Apache-2.0
#include <future>
#include <thread>
#include <latch>
#include <atomic>
#include <memory>
#include <chrono>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
static_assert(std::is_nothrow_copy_constructible_v<std::shared_future<int>>);
int main(){
    std::promise<int> producer;
    auto unique=producer.get_future();
    auto shared=unique.share();
    expect(!unique.valid() && shared.valid());
    auto copy=shared;
    std::latch entered(2);
    std::atomic<unsigned> matches=0;
    std::thread first([shared,&entered,&matches]{entered.count_down();if(shared.get()==42)matches.fetch_add(1);});
    std::thread second([copy,&entered,&matches]{entered.count_down();copy.wait();if(copy.get()==42)matches.fetch_add(1);});
    entered.wait();producer.set_value(42);first.join();second.join();
    expect(matches.load()==2 && std::addressof(shared.get())==std::addressof(copy.get()));
    auto result=shared.try_get();
    expect(result && result->get()==42 && shared.valid());
    std::shared_future<int> broken;
    {
        std::promise<int> abandoned;broken=abandoned.get_future().share();
    }
    auto error=broken.try_get(),again=broken.try_get();
    expect(!error && !again && error.error()==std::future_errc::broken_promise && broken.valid());
    std::promise<std::unique_ptr<int>> owner;
    auto owned=owner.get_future().share();
    auto owned_copy=owned;
    owner.set_value(std::unique_ptr<int>(new int(7)));
    expect(*owned.get()==7 && std::addressof(owned.get())==std::addressof(owned_copy.get()));
    int value=1;
    std::promise<int&> reference;
    auto borrowed=reference.get_future().share();
    reference.set_value(value);
    borrowed.get()=9;
    auto wrapped=borrowed.try_get();wrapped->get()=11;
    expect(value==11);
    std::promise<void> signal;
    auto ready=signal.get_future().share(),also=ready;
    expect(ready.wait_for(0ms)==std::future_status::timeout);
    signal.set_value();
    ready.get();also.get();
    expect(bool(ready.try_get()) && ready.valid());
    auto transfer=std::move(copy);
    expect(!copy.valid() && transfer.get()==42);
    std::future<int> empty;
    auto absent=empty.share();
    expect(!absent.valid() && !absent.try_get());
    return finish();
}
