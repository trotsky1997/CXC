// P4453R1
#include <execution>
#include <memory>
namespace ex = std::execution;
struct Environment {
    std::allocator<long> query(ex::get_allocator_t) const noexcept {return {};}
};
struct Override : Environment {
    using Environment::query;
    std::allocator<int> query(ex::get_scheduler_allocator_t) const noexcept {return {};}
};
static_assert(noexcept(ex::get_scheduler_allocator(Environment{})));
static_assert(std::same_as<decltype(ex::get_scheduler_allocator(Environment{})),std::allocator<long>>);
static_assert(std::same_as<decltype(ex::get_scheduler_allocator(Override{})),std::allocator<int>>);
int main(){}
