// SPDX-License-Identifier: Apache-2.0
#include <atomic>

using Callback = int (*)(int);
int increment(int n) { return n + 1; }
int twice(int n) { return 2 * n; }

int main() {
    std::atomic<Callback> hook{};
    if (hook.load() != nullptr || !hook.is_lock_free()) return 1;
    hook.store(increment, std::memory_order_release);
    if (hook.load(std::memory_order_acquire)(41) != 42) return 2;
    Callback expected = twice;
    if (hook.compare_exchange_strong(expected, nullptr, std::memory_order_acq_rel,
                                     std::memory_order_acquire) || expected != increment) return 3;
    if (!hook.compare_exchange_strong(expected, twice) || expected != increment) return 4;
    if (hook.exchange(nullptr)(21) != 42 || hook.load() != nullptr) return 5;

    int n = 6;
    std::atomic<int*> value{&n};
    int* previous = nullptr;
    if (value.compare_exchange_weak(previous, nullptr) || previous != &n) return 6;
    if (value.exchange(nullptr) != &n || value.load()) return 7;

    hook = twice;
    value.store(&n);
    n = 21;
    return hook.load()(*value.load());
}
