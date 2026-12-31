// SPDX-License-Identifier: Apache-2.0
#include <chrono>
#include <thread>
#include <condition_variable>
#include <mutex>
#include <atomic>
#include <stop_token>
int main(){
    using namespace std::chrono;
    std::mutex gate;
    std::condition_variable cv;
    std::unique_lock<std::mutex> lock(gate);
    bool released=false;
    if(cv.wait_for(lock,nanoseconds(0))!=std::cv_status::timeout)return 1;
    auto until=steady_clock::now()+milliseconds(1);
    if(cv.wait_until(lock,until,[&]{return released;}))return 2;
    if(steady_clock::now()<until||!lock.owns_lock())return 3;
    std::thread setter([&](){
        std::lock_guard<std::mutex> hold(gate);
        released=true;
        cv.notify_all();
    });
    if(!cv.wait_for(lock,seconds(2),[&]{return released;}))return 4;
    lock.unlock();setter.join();
    std::condition_variable_any any;
    std::stop_source source;
    std::thread request([&](){source.request_stop();});
    lock.lock();
    if(any.wait_for(lock,source.get_token(),seconds(2),[]{return false;}))return 5;
    if(!lock.owns_lock())return 6;
    lock.unlock();request.join();
    return 42;
}
