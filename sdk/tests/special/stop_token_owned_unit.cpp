// SPDX-License-Identifier: Apache-2.0
#include <stop_token>
#include <thread>
#include <latch>
#include <atomic>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
static_assert(std::is_nothrow_copy_constructible_v<std::stop_source>);
static_assert(std::is_nothrow_move_constructible_v<std::stop_token>);
int main(){
    std::stop_token empty;
    std::stop_source absent(std::nostopstate);
    expect(!empty.stop_possible() && !empty.stop_requested());
    expect(!absent.stop_possible() && !absent.request_stop() && absent.get_token()==empty);
    std::stop_source original;
    auto token=original.get_token();
    auto copy=original;
    expect(original==copy && token==copy.get_token() && token.stop_possible() && !token.stop_requested());
    std::stop_source moved(std::move(copy));
    expect(!copy.stop_possible() && moved==original);
    expect(moved.request_stop() && original.stop_requested() && token.stop_requested());
    expect(!original.request_stop());
    std::stop_token orphan;
    {std::stop_source only;orphan=only.get_token();expect(orphan.stop_possible());}
    expect(!orphan.stop_possible() && !orphan.stop_requested());
    std::stop_token retained;
    {std::stop_source only;retained=only.get_token();only.request_stop();}
    expect(retained.stop_possible() && retained.stop_requested());
    std::stop_source first,second;
    auto old=first.get_token(),replacement=second.get_token();
    first=second;
    expect(!old.stop_possible() && first.get_token()==replacement);
    std::stop_source swap_left,swap_right;
    auto left=swap_left.get_token(),right=swap_right.get_token();
    std::swap(swap_left,swap_right);swap_left.request_stop();
    expect(right.stop_requested() && !left.stop_requested());
    std::stop_source concurrent;
    std::atomic<int> callbacks=0;
    std::stop_callback callback(concurrent.get_token(),[&]()noexcept{callbacks.fetch_add(1,std::memory_order_relaxed);});
    constexpr int count=4;
    std::latch start(count+1);
    bool requests[count]={};
    std::thread workers[count];
    for(int i=0;i<count;++i)workers[i]=std::thread([&,i,source=concurrent]()mutable{
        start.arrive_and_wait();requests[i]=source.request_stop();
    });
    start.arrive_and_wait();
    int winners=0;
    for(int i=0;i<count;++i){workers[i].join();if(requests[i])++winners;}
    expect(winners==1 && callbacks.load(std::memory_order_relaxed)==1);
    return finish();
}
