#include <thread>
#include <string>
#include <string_view>
#include <type_traits>
#include <memory>
#include <pthread.h>
static_assert(__cpp_lib_thread_attributes == 202606L);
static_assert(!std::is_move_constructible_v<std::thread::name_hint<char>>);
int main(){
    int result = 0;
    std::string name = "cx.work";
    auto check = [&](std::unique_ptr<int> value) {
        char buf[64]{};
        if (::pthread_getname_np(::pthread_self(),buf,sizeof buf) || std::string_view(buf) != "cx.work") result |= 1;
        if (*value != 42) result |= 2;
#ifdef __linux__
        ::pthread_attr_t attr;
        if (::pthread_getattr_np(::pthread_self(), &attr)) { result |= 4; return; }
        size_t n{};
        if (::pthread_attr_getstacksize(&attr,&n) || n != 4*1024*1024) result |= 8;
        ::pthread_attr_destroy(&attr);
#endif
    };
    std::thread t(std::thread::name_hint{name}, std::thread::stack_size_hint{4*1024*1024},
                  check, std::make_unique<int>(42));
    name = "other";
    if (!t.joinable()) return 16;
    t.join();
    return result;
}
