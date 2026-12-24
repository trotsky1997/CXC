// SPDX-License-Identifier: Apache-2.0
#include <condition_variable>
#include <mutex>
#include <thread>
#include <stop_token>
#include <semaphore>
#include <chrono>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
int main(){
    std::condition_variable_any changed;
    std::mutex mutex;
    std::stop_source before_queue;
    std::unique_lock<std::mutex> held(mutex);
    bool first=true;
    const bool raced=changed.wait(held,before_queue.get_token(),[&]{
        if(first){first=false;before_queue.request_stop();}
        return false;
    });
    expect(!raced && held.owns_lock());
    expect(changed.wait(held,before_queue.get_token(),[]{return true;}));
    expect(!changed.wait_for(held,std::stop_token{},0ms,[]{return false;}));
    expect(!changed.wait_until(held,std::stop_token{},std::chrono::steady_clock::now(),[]{return false;}));
    held.unlock();
    std::binary_semaphore entered(0);
    bool stopped_result=true,owns_after=false;
    std::jthread cancelled([&](std::stop_token token){
        std::unique_lock<std::mutex> lock(mutex);
        entered.release();
        stopped_result=changed.wait(lock,token,[]{return false;});
        owns_after=lock.owns_lock();
    });
    entered.acquire();cancelled.request_stop();cancelled.join();
    expect(!stopped_result && owns_after);
    bool ready=false,ready_result=false;
    std::stop_source normal;
    std::thread waiter([&]{
        std::unique_lock<std::mutex> lock(mutex);entered.release();
        ready_result=changed.wait_for(lock,normal.get_token(),1s,[&]{return ready;});
    });
    entered.acquire();
    {std::lock_guard lock(mutex);ready=true;}changed.notify_all();waiter.join();
    expect(ready_result && !normal.stop_requested());
    bool timed=false;
    std::jthread until([&](std::stop_token token){
        std::unique_lock<std::mutex> lock(mutex);entered.release();
        timed=changed.wait_until(lock,token,std::chrono::steady_clock::now()+1s,[]{return false;});
    });
    entered.acquire();until.request_stop();until.join();expect(!timed);
    return finish();
}
