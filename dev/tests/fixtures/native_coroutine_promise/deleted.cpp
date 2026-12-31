// SPDX-License-Identifier: Apache-2.0
#include <coroutine>

struct Unavailable { Unavailable() = delete; };
struct Task {
    struct promise_type {
        promise_type() noexcept = default;
        Unavailable missing;
        Task get_return_object() { return {}; }
        std::suspend_never initial_suspend() noexcept { return {}; }
        std::suspend_never final_suspend() noexcept { return {}; }
        void return_void() noexcept {}
        void unhandled_exception() noexcept {}
    };
};
Task invalid(int) { co_return; }
