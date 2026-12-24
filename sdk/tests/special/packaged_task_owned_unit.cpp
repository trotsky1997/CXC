// SPDX-License-Identifier: Apache-2.0
#include <future>
#include <memory>
#include <string>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using namespace runtime_unit;
struct LvalueOnly{
    std::unique_ptr<int> value;
    explicit LvalueOnly(int n):value(new int(n)){}
    LvalueOnly(LvalueOnly&&)noexcept=default;
    LvalueOnly(const LvalueOnly&)=delete;
    int operator()(int n)&{return *value+=n;}
    int operator()(int)&&=delete;
};
struct ImmovableResult{
    inline static int alive=0;
    int value;
    explicit ImmovableResult(int n):value(n){++alive;}
    ImmovableResult(const ImmovableResult&)=delete;
    ImmovableResult(ImmovableResult&&)=delete;
    ~ImmovableResult(){--alive;}
};
struct Prvalue{int operator()()const{return 1;}};
static int twice(int n)noexcept{return n*2;}
static_assert(!std::is_copy_constructible_v<std::packaged_task<int()>>);
static_assert(std::is_nothrow_move_constructible_v<std::packaged_task<int()>>);
static_assert(std::is_constructible_v<std::packaged_task<int(int)>,LvalueOnly>);
static_assert(!std::is_constructible_v<std::packaged_task<const int&()>,Prvalue>);
int main(){
    std::packaged_task<int(int)> empty;
    expect(!empty.valid());
    auto missing=empty.try_get_future();
    expect(!missing && missing.error()==std::future_errc::no_state);
    auto not_called=empty.try_invoke(4);
    expect(!not_called && not_called.error()==std::future_errc::no_state);
    auto not_deferred=empty.try_make_ready_at_thread_exit(4);
    expect(!not_deferred && not_deferred.error()==std::future_errc::no_state);
    auto not_reset=empty.try_reset();
    expect(!not_reset && not_reset.error()==std::future_errc::no_state);
    std::packaged_task pointer(&twice);
    static_assert(std::is_same_v<decltype(pointer),std::packaged_task<int(int)>>);
    auto doubled=pointer.get_future();pointer(21);
    expect(pointer.valid() && doubled.get()==42);
    auto duplicate_future=pointer.try_get_future();
    expect(!duplicate_future && duplicate_future.error()==std::future_errc::future_already_retrieved);
    std::packaged_task lambda([](short n){return long(n)+3;});
    static_assert(std::is_same_v<decltype(lambda),std::packaged_task<long(short)>>);
    lambda(4);expect(lambda.get_future().get()==7);
    std::packaged_task<int(int)> owned(LvalueOnly(5));
    auto first=owned.get_future();owned(2);expect(first.get()==7);
    owned.reset();
    auto second=owned.get_future();owned(3);expect(second.get()==10);
    std::packaged_task<std::string()> converted([]{return "CX";});
    auto text=converted.get_future();converted();expect(text.get()=="CX");
    std::packaged_task<std::unique_ptr<int>(std::unique_ptr<int>)> transfer(
        [](std::unique_ptr<int> value){*value+=1;return value;});
    auto returned=transfer.get_future();
    auto input=std::unique_ptr<int>(new int(16));transfer(std::move(input));
    expect(!input && *returned.get()==17);
    int reference=3;
    std::packaged_task<int&(int&)> borrowed([](int& value)->int&{return value;});
    auto ref=borrowed.get_future();borrowed(reference);ref.get()=9;expect(reference==9);
    int discarded=0;
    std::packaged_task<void(int)> completion([&](int n){discarded=n;return n+1;});
    auto done=completion.get_future();completion(12);done.get();expect(discarded==12);
    {
        std::packaged_task<ImmovableResult()> factory([]{return ImmovableResult(29);});
        auto value=factory.get_future().share();factory();
        expect(ImmovableResult::alive==1 && value.get().value==29);
        factory.reset();value={};
        expect(ImmovableResult::alive==0);
    }
    expect(ImmovableResult::alive==0);
    return finish();
}
