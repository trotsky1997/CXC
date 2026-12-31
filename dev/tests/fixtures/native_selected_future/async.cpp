// SPDX-License-Identifier: Apache-2.0
#include <future>
#include <memory>
#include <utility>
#include <atomic>
int main(){
    auto p=std::make_unique<int>(41);
    auto ready=std::async(std::launch::async,[q=std::move(p)]()mutable{return ++*q;});
    if(p||ready.get()!=42)return 1;
    auto raised=std::async(std::launch::async,[](int x)->int{throw x;},42);
    try{raised.get();return 2;} catch(int x){if(x!=42||raised.valid())return 3;}
    std::atomic<int> done{0};
    {auto worker=std::async(std::launch::async,[&]{done.store(42);});}
    return done.load();
}
