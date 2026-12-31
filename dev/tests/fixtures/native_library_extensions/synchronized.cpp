// SPDX-License-Identifier: Apache-2.0
#include <latch>
#include <any>
#include <atomic>
#include <thread>

using Callback = int (*)(int);
int twice(int n) { return 2 * n; }

int main() {
    std::atomic<Callback> hook{};
    std::atomic<int*> value{};
    int n = 0;
    std::any answer;
    std::latch ready(1);
    if (ready.try_wait()) return 8;
    std::thread worker([&] {
        n = 21;
        value.store(&n, std::memory_order_relaxed);
        hook.store(twice, std::memory_order_relaxed);
        answer = 42;
        ready.count_down();
    });
    ready.wait();
    const auto observed = hook.load(std::memory_order_relaxed);
    const auto argument = value.load(std::memory_order_relaxed);
    const int published = argument ? *argument : 0;
    const auto transferred = std::any_cast<int>(&answer);
    worker.join();
    if (!ready.try_wait() || observed != twice || argument != &n) return 9;
    if (!transferred || *transferred != 42) return 10;
    return observed(published);
}
