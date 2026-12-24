// SPDX-License-Identifier: Apache-2.0
#include <future>
#include <thread>
#include <semaphore>
#include <memory>
#include <string>
#include <chrono>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
using namespace std::chrono_literals;
struct BlockingCopy{
    inline static std::binary_semaphore* entered=nullptr;
    inline static std::binary_semaphore* proceed=nullptr;
    int value;
    explicit BlockingCopy(int n)noexcept:value(n){}
    BlockingCopy(const BlockingCopy& other):value(other.value){entered->release();proceed->acquire();}
    BlockingCopy(BlockingCopy&& other)noexcept:value(other.value){other.value=-1;}
};
static_assert(!std::is_copy_constructible_v<std::future<int>>);
static_assert(!std::is_copy_constructible_v<std::promise<int>>);
static_assert(std::is_nothrow_move_constructible_v<std::future<int>>);
int main(){
    std::promise<int> producer;
    auto value=producer.get_future();
    expect(value.valid() && value.wait_for(0ms)==std::future_status::timeout);
    auto duplicate=producer.try_get_future();
    expect(!duplicate && duplicate.error()==std::future_errc::future_already_retrieved);
    producer.set_value(42);
    expect(value.wait_until(std::chrono::steady_clock::now())==std::future_status::ready);
    expect(value.get()==42 && !value.valid());
    auto consumed=value.try_get();
    expect(!consumed && consumed.error()==std::future_errc::no_state);
    std::promise<long> convertible;
    auto converted=convertible.get_future();
    convertible.set_value(7);
    expect(converted.get()==7);
    std::promise<std::string> text;
    auto text_value=text.get_future();
    text.set_value("CX");
    expect(text_value.get()=="CX");
    std::promise<int> late;
    late.set_value(9);
    expect(late.get_future().get()==9);
    std::future<int> broken;
    {
        std::promise<int> abandoned;
        broken=abandoned.get_future();
    }
    expect(broken.wait_for(0ms)==std::future_status::ready);
    auto error=broken.try_get();
    expect(!error && error.error()==std::future_errc::broken_promise && !broken.valid());
    std::promise<int> old_provider,new_provider;
    auto old=old_provider.get_future(),replacement=new_provider.get_future();
    old_provider=std::move(new_provider);
    auto abandoned_old=old.try_get();
    expect(!abandoned_old && abandoned_old.error()==std::future_errc::broken_promise);
    auto moved_from=new_provider.try_set_value(1);
    expect(!moved_from && moved_from.error()==std::future_errc::no_state);
    old_provider.set_value(13);
    expect(replacement.get()==13);
    std::promise<std::unique_ptr<int>> owner;
    auto owned=owner.get_future();
    auto first=std::unique_ptr<int>(new int(17));
    expect(bool(owner.try_set_value(std::move(first))) && !first);
    auto untouched=std::unique_ptr<int>(new int(19));
    auto repeated=owner.try_set_value(std::move(untouched));
    expect(!repeated && repeated.error()==std::future_errc::promise_already_satisfied && untouched && *untouched==19);
    expect(*owned.get()==17);
    std::promise<int> concurrent;
    auto raced=concurrent.get_future();
    cx::future::result<void> one,two;
    std::thread left([&]{one=concurrent.try_set_value(1);});
    std::thread right([&]{two=concurrent.try_set_value(2);});
    left.join();right.join();
    expect(bool(one)!=bool(two));
    expect((one?two.error():one.error())==std::future_errc::promise_already_satisfied);
    const int winner=raced.get();
    expect((one && winner==1) || (two && winner==2));
    std::binary_semaphore entered(0),proceed(0);
    BlockingCopy::entered=&entered;BlockingCopy::proceed=&proceed;
    BlockingCopy source(23);
    std::promise<BlockingCopy> slow;
    auto pending=slow.get_future();
    std::thread setter([&]{slow.set_value(source);});
    entered.acquire();
    expect(pending.wait_for(1ms)==std::future_status::timeout);
    proceed.release();setter.join();
    expect(pending.get().value==23);
    BlockingCopy::entered=BlockingCopy::proceed=nullptr;
    std::promise<void> completion;
    auto completed=completion.get_future();
    completion.set_value();completed.get();
    expect(!completed.valid());
    int reference=3;
    std::promise<int&> referent;
    auto referred=referent.get_future();
    referent.set_value(reference);
    referred.get()=5;
    expect(reference==5);
    return finish();
}
