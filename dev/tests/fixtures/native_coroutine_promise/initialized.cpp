// SPDX-License-Identifier: Apache-2.0
#include <coroutine>
#include <new>

// Deliberately nonzero frame bytes make a missing default member or base
// initializer visible even on the first allocation.
struct FrameStorage {
    static void* operator new(std::size_t n) {
        auto* bytes = static_cast<unsigned char*>(::operator new(n));
        for (std::size_t i = 0; i < n; ++i) bytes[i] = 0x5a;
        return bytes;
    }
    static void operator delete(void* memory) noexcept { ::operator delete(memory); }
};

struct State : FrameStorage {
    State() noexcept = default;
    int ready = 17;
    int started = 0;
};

struct Guard {
    static inline int live = 0;
    int value;
    Guard() : value(19) { ++live; }
    ~Guard() { --live; }
};

struct Task {
    struct promise_type : State {
        // Only coroutine initialization names this constructor.
        promise_type() noexcept = default;
        Guard resource;
        int result = 6;
        Task get_return_object() noexcept {
            return {std::coroutine_handle<promise_type>::from_promise(*this)};
        }
        std::suspend_always initial_suspend() noexcept { return {}; }
        std::suspend_always final_suspend() noexcept { return {}; }
        void return_value(int n) noexcept { started = 1; result += n; }
        void unhandled_exception() noexcept { __builtin_trap(); }
    };
    std::coroutine_handle<promise_type> handle;
    ~Task() { handle.destroy(); }
};

Task produce(int n) { co_return n; }
Task no_arguments() { co_return 36; }

// An argument-taking promise remains preferred to default initialization.
struct Direct {
    struct promise_type : FrameStorage {
        promise_type() = delete;
        explicit promise_type(int& n) : result(n) {}
        int result;
        Direct get_return_object() { return {std::coroutine_handle<promise_type>::from_promise(*this)}; }
        std::suspend_always initial_suspend() noexcept { return {}; }
        std::suspend_always final_suspend() noexcept { return {}; }
        void return_void() noexcept {}
        void unhandled_exception() noexcept { __builtin_trap(); }
    };
    std::coroutine_handle<promise_type> handle;
    ~Direct() { handle.destroy(); }
};
Direct direct(int) { co_return; }

bool exercise(Task task) {
    auto& state = task.handle.promise();
    if (Guard::live != 1 || state.ready != 17 || state.resource.value != 19 ||
        state.started != 0 || state.result != 6) return false;
    task.handle.resume();
    return task.handle.done() && state.started == 1 && state.result == 42;
}
int main() {
    for (int i = 0; i < 3; ++i) {
        if (!exercise(produce(36))) return 1;
        if (Guard::live != 0) return 2;
        if (!exercise(no_arguments())) return 3;
        if (Guard::live != 0) return 4;
    }
    auto selected = direct(42);
    return selected.handle.promise().result;
}
