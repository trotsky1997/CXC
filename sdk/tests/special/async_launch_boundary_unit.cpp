// SPDX-License-Identifier: Apache-2.0
#include <future>
#include <memory>
#include <chrono>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
static int starts=0;
static void* unavailable(void(*entry)(void*),void* argument,__SIZE_TYPE__ size)noexcept{
    static_cast<void>(entry);static_cast<void>(argument);static_cast<void>(size);++starts;return nullptr;
}
struct LaunchResource{int* destroyed;~LaunchResource(){++*destroyed;}};
static_assert(((std::launch::async|std::launch::deferred)&std::launch::async)==std::launch::async);
static_assert((std::launch::async^std::launch::deferred)==(std::launch::async|std::launch::deferred));
int main(){
    int calls=0;
    auto fallback=cx::detail::future::launch_task_on(unavailable,std::launch::async|std::launch::deferred,
        [owned=std::unique_ptr<int>(new int(20)),&calls]{++calls;return *owned+1;});
    expect(bool(fallback) && starts==1 && calls==0);
    expect(fallback->wait_for(0ms)==std::future_status::deferred);
    expect(fallback->get()==21 && calls==1);
    int destroyed=0;
    auto failed=cx::detail::future::launch_task_on(unavailable,std::launch::async,
        [owned=std::unique_ptr<LaunchResource>(new LaunchResource{&destroyed}),&calls]{static_cast<void>(owned);++calls;return 1;});
    expect(!failed && failed.error()==cx::future::launch_errc::resource_unavailable);
    expect(starts==2 && calls==1 && destroyed==1);
    auto deferred=cx::detail::future::launch_task_on(unavailable,std::launch::deferred,[&]{++calls;return 23;});
    expect(bool(deferred) && starts==2 && calls==1);
    expect(deferred->get()==23 && calls==2);
    auto invalid=cx::future::try_async(static_cast<std::launch>(0),[&]{++calls;return 1;});
    expect(!invalid && invalid.error()==cx::future::launch_errc::invalid_policy && calls==2);
    auto unsupported=cx::future::try_async(static_cast<std::launch>(8),[]{return 1;});
    expect(!unsupported && unsupported.error()==cx::future::launch_errc::invalid_policy);
    auto allowed=cx::future::try_async(std::launch::deferred,[]{return 29;});
    expect(bool(allowed) && allowed->get()==29);
    std::launch flags=std::launch::async;flags|=std::launch::deferred;flags&=~std::launch::deferred;
    expect(flags==std::launch::async);
    return finish();
}
