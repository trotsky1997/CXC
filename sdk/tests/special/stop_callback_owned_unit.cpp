// SPDX-License-Identifier: Apache-2.0
#include <stop_token>
#include <thread>
#include <functional>
#include <memory>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using Callback=std::stop_callback<std::function<void()>>;
static_assert(!std::is_copy_constructible_v<Callback> && !std::is_move_constructible_v<Callback>);
struct RvalueStop{
    std::unique_ptr<int> value;
    int* result;
    explicit RvalueStop(int& output):value(new int(17)),result(&output){}
    RvalueStop(RvalueStop&&)noexcept=default;
    RvalueStop(const RvalueStop&)=delete;
    void operator()()&&noexcept{*result=*value;}
    void operator()() & =delete;
};
int main(){
    const auto caller=std::this_thread::get_id();
    std::thread::id executor;
    int calls=0;
    std::stop_source source;
    std::stop_callback registered(source.get_token(),[&]()noexcept{executor=std::this_thread::get_id();++calls;});
    expect(source.request_stop() && calls==1 && executor==caller);
    expect(!source.request_stop() && calls==1);
    int immediate=0;
    std::stop_callback after(source.get_token(),RvalueStop(immediate));
    expect(immediate==17);
    std::stop_source removed;
    {std::stop_callback forgotten(removed.get_token(),[&]()noexcept{++calls;});}
    removed.request_stop();expect(calls==1);
    std::stop_source pair;
    int pair_calls=0;
    std::unique_ptr<Callback> left,right;
    left=std::unique_ptr<Callback>(new Callback(pair.get_token(),std::function<void()>([&]{
        ++pair_calls;right.reset();
    })));
    right=std::unique_ptr<Callback>(new Callback(pair.get_token(),std::function<void()>([&]{
        ++pair_calls;left.reset();
    })));
    pair.request_stop();expect(pair_calls==1);
    std::stop_source self_source;
    int continued=0;
    std::unique_ptr<Callback> self;
    self=std::unique_ptr<Callback>(new Callback(self_source.get_token(),std::function<void()>([&]{
        auto* result=&continued;
        auto* registration=&self;
        registration->reset();
        ++*result;
    })));
    expect(self_source.request_stop() && !self && continued==1);
    std::stop_source nested;
    int outer=0,inner=0;
    std::stop_callback recursive(nested.get_token(),[&]()noexcept{
        ++outer;
        std::stop_callback immediate_nested(nested.get_token(),[&]()noexcept{++inner;});
    });
    nested.request_stop();expect(outer==1 && inner==1);
    return finish();
}
