#include <execution>
static_assert(__cpp_lib_senders>=202506L);
static_assert(__cpp_lib_parallel_scheduler>=202506L);
static_assert(__cpp_lib_task>=202506L);
namespace ex=std::execution;
static_assert(ex::sender<decltype(ex::just(1))>);
ex::task<int> one() {co_return 1;}
ex::task<int> compute() {
    int m=co_await one();
    int n=co_await ex::just(41);
    co_return m+n;
}
int main(){
    auto x=ex::just(21)|ex::then([](int x){return 2*x;});
    auto [n]=std::this_thread::sync_wait(std::move(x)).value();
    if(n!=42)return 1;
    auto par=ex::get_parallel_scheduler();
    auto [k]=std::this_thread::sync_wait(ex::starts_on(par,ex::just(2))).value();
    if (k!=2) return 2;
    auto [v]=std::this_thread::sync_wait(compute()).value();
    return v!=42;
}
