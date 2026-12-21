// P3950R1
#include <coroutine>
struct Task {
    static inline int result = 0;
    struct promise_type {
        Task get_return_object() { return {}; }
        std::suspend_never initial_suspend() noexcept { return {}; }
        std::suspend_never final_suspend() noexcept { return {}; }
        void return_void() noexcept { result = 1; }
        void return_value(int x) noexcept { result = x; }
        void unhandled_exception() noexcept { result = -1; }
    };
};
Task perform(bool has_value) {
    if (has_value) co_return 42;
    co_return;
}
int main() {
    perform(false);
    if (Task::result != 1) return 1;
    perform(true);
    return Task::result != 42;
}
