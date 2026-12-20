#include <thread>
#include <atomic>
#include <string_view>
#include <pthread.h>
int main() {
    std::atomic<int> result{0};
    {
        std::jthread t(std::jthread::stack_size_hint(0), std::jthread::name_hint("cx.stop"),
            [&](std::stop_token token,int n) {
                char buf[32]{};
                if (pthread_getname_np(pthread_self(), buf, sizeof buf) || std::string_view(buf)!="cx.stop") return;
                while (!token.stop_requested()) std::this_thread::yield();
                result.store(n);
            }, 7);
        t.request_stop();
    }
    if (result != 7) return 1;
    std::jthread b(std::jthread::name_hint{"cx.demo"}, [&] { result.store(9); });
    b.join();
    return result != 9;
}
