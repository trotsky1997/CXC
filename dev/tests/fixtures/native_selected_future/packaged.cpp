// SPDX-License-Identifier: Apache-2.0
#include <future>
#include <stop_token>
#include <memory>
int main(){
    std::packaged_task<int(std::stop_token)> task([data=std::make_unique<int>(42)](std::stop_token stop)mutable{
        if(stop.stop_requested())throw *data;
        return *data;
    });
    auto f=task.get_future();
    task(std::stop_token{});
    if(f.get()!=42)return 1;
    task.reset();
    auto other=task.get_future();
    std::stop_source stop;stop.request_stop();task(stop.get_token());
    try{other.get();return 2;}catch(int i){return i;}
}
