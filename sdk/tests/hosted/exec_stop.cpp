#include <stop_token>
#include <type_traits>
#include <atomic>
#include <thread>
static_assert(std::stoppable_token<std::stop_token>);
static_assert(std::stoppable_token<std::inplace_stop_token>);
static_assert(std::unstoppable_token<std::never_stop_token>);
int main() {
    std::inplace_stop_source s;
    auto tok=s.get_token();
    std::atomic<int> n{0};
    auto cb=[&]()noexcept{++n;};
    static_assert(std::is_same_v<std::stop_token::callback_type<decltype(cb)>,std::stop_callback<decltype(cb)>>);
    std::stop_callback_for_t<decltype(tok),decltype(cb)> reg(tok,cb);
    std::thread a([&]{s.request_stop();});
    std::thread b([&]{s.request_stop();});
    a.join();b.join();
    if (!tok.stop_requested()||s.request_stop()||n!=1)return 1;
    std::inplace_stop_callback late(tok,cb);
    return n!=2;
}
