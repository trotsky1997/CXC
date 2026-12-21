#include <execution>
#include <concepts>
#include <memory>
#include <tuple>
#include <utility>
namespace ex=std::execution;
template<class Tag,class Sender> bool check(Sender sender) {
    auto& [tag, fn, child] = sender;
    static_assert(std::same_as<std::remove_cvref_t<decltype(tag)>,Tag>);
    static_assert(ex::sender<decltype(child)>);
    static_assert(!std::copy_constructible<decltype(fn)>);
    auto result=std::this_thread::sync_wait(std::move(sender));
    return result && *result == std::tuple{42};
}
int main(){
    auto plus=[v=std::make_unique<int>(40)](int& i) { return ex::just(i + *v); };
    auto recover=[v=std::make_unique<int>(6)](int& i) { return ex::just(i * *v); };
    auto resume=[v=std::make_unique<int>(42)] { return ex::just(*v); };
    if (!check<ex::let_value_t>(ex::let_value(ex::just(2),std::move(plus)))) return 1;
    if (!check<ex::let_error_t>(ex::let_error(ex::just_error(7),std::move(recover)))) return 2;
    return !check<ex::let_stopped_t>(ex::let_stopped(ex::just_stopped(),std::move(resume)));
}
