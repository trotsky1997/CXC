// SPDX-License-Identifier: Apache-2.0
#include <thread>
#include <stop_token>
#include <semaphore>
#include <future>
#include <memory>
#include <atomic>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
struct BothEntries{
    int* selected;
    void operator()()&&noexcept{*selected=1;}
    void operator()(std::stop_token)&&noexcept{*selected=2;}
};
static_assert(!std::is_copy_constructible_v<std::jthread>);
static_assert(std::is_nothrow_move_constructible_v<std::jthread>);
int main(){
    std::jthread empty;
    expect(!empty.joinable() && empty.get_id()==std::thread::id());
    expect(!empty.get_stop_token().stop_possible() && !empty.request_stop());
    std::binary_semaphore entered(0),stop(0);
    std::atomic<bool> finished=false;
    {
        std::jthread automatic([&](std::stop_token token){
            std::stop_callback wake(token,[&]()noexcept{stop.release();});
            entered.release();stop.acquire();finished.store(token.stop_requested(),std::memory_order_release);
        });
        entered.acquire();expect(automatic.joinable() && automatic.get_stop_source().stop_possible());
    }
    expect(finished.load(std::memory_order_acquire));
    int value=0;
    std::jthread plain([&](std::unique_ptr<int> input){value=*input;},std::unique_ptr<int>(new int(42)));
    plain.join();expect(value==42 && !plain.get_stop_token().stop_requested());
    int selected=0;
    std::jthread overloaded(BothEntries{&selected});overloaded.join();expect(selected==2);
    std::binary_semaphore moving_entered(0),moving_stop(0);
    std::jthread original([&](std::stop_token token){
        std::stop_callback wake(token,[&]()noexcept{moving_stop.release();});
        moving_entered.release();moving_stop.acquire();
    });
    moving_entered.acquire();
    const auto id=original.get_id();
    auto source=original.get_stop_source();
    auto token=original.get_stop_token();
    std::jthread moved(std::move(original));
    expect(!original.joinable() && !original.get_stop_source().stop_possible() && moved.get_id()==id);
    expect(source.request_stop());moved.join();expect(token.stop_requested());
    std::binary_semaphore old_entered(0),old_stop(0),new_entered(0),new_stop(0);
    std::atomic<bool> old_done=false,new_done=false;
    std::jthread destination([&](std::stop_token signal){
        std::stop_callback wake(signal,[&]()noexcept{old_stop.release();});
        old_entered.release();old_stop.acquire();old_done.store(true,std::memory_order_release);
    });
    std::jthread incoming([&](std::stop_token signal){
        std::stop_callback wake(signal,[&]()noexcept{new_stop.release();});
        new_entered.release();new_stop.acquire();new_done.store(true,std::memory_order_release);
    });
    old_entered.acquire();new_entered.acquire();
    destination=std::move(incoming);
    expect(old_done.load(std::memory_order_acquire) && !incoming.joinable());
    destination=std::move(destination);
    expect(destination.joinable());destination.request_stop();destination.join();
    expect(new_done.load(std::memory_order_acquire));
    auto detached_stop=std::make_shared<std::binary_semaphore>(0);
    std::promise<void> provider;
    auto detached_finished=provider.get_future();
    std::stop_source retained(std::nostopstate);
    std::stop_token detached_token;
    {
        std::jthread detached([event=detached_stop,provider=std::move(provider)](std::stop_token signal)mutable{
            std::stop_callback wake(signal,[event]()noexcept{event->release();});
            event->acquire();provider.set_value_at_thread_exit();
        });
        retained=detached.get_stop_source();detached_token=detached.get_stop_token();detached.detach();
    }
    expect(!detached_token.stop_requested());retained.request_stop();detached_finished.get();
    return finish();
}
