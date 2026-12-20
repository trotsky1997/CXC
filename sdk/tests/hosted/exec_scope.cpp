#include <execution>
#include <atomic>
namespace ex=std::execution;
static_assert(__cpp_lib_counting_scope>=202506L);
int main(){
    ex::counting_scope scope;
    auto par=ex::get_parallel_scheduler();
    std::atomic<int> hits{},failed{};
    for (int i=0;i<24;++i) {
        auto task=ex::starts_on(par,ex::just()|ex::then([&]() noexcept { ++hits; })) |
            ex::upon_error([&](auto&&) noexcept {++failed;});
        ex::spawn(std::move(task),scope.get_token());
    }
    auto f=ex::spawn_future(ex::just(42),scope.get_token());
    auto v=std::this_thread::sync_wait(std::move(f));
    auto done=std::this_thread::sync_wait(scope.join());
    return failed.load()!=0||!done||!v||std::get<0>(*v)!=42||hits.load()!=24;
}
