// SPDX-License-Identifier: Apache-2.0
#include <atomic>
#include <functional>
#include <stop_token>
#include <thread>
#include <utility>
int main(){
    std::stop_token detached;
    if(detached.stop_possible()||detached.stop_requested())return 1;
    { std::stop_source origin;detached=origin.get_token();if(!detached.stop_possible())return 2; }
    if(detached.stop_possible()||detached.stop_requested())return 3;
    std::stop_source origin,second=origin;
    auto token=origin.get_token();
    std::atomic<int> invoked{0};
    std::stop_callback cb(token,[&]() noexcept {++invoked;});
    {std::stop_callback cb2(token,[&]()noexcept{invoked+=100;});}
    std::thread requester([&](){second.request_stop();});
    requester.join();
    if(invoked.load()!=1||!token.stop_requested()||origin.request_stop())return 4;
    std::stop_callback<std::function<void()>> late(token,[&]{invoked+=2;});
    if(invoked.load()!=3)return 5;
    std::atomic<int> state{0};
    {
        std::jthread worker([&](std::stop_token self,int n) {
            state.store(n);
            while(!self.stop_requested())std::this_thread::yield();
            state.store(n+1);
        },41);
        while(state.load()==0)std::this_thread::yield();
        std::jthread moved=std::move(worker);
        if(!moved.joinable()||worker.joinable()||state.load()!=41)return 6;
    }
    if(state.load()!=42)return 7;
    {std::jthread other([&](){state.store(15);});}
    if(state.load()!=15)return 8;
    return 42;
}
