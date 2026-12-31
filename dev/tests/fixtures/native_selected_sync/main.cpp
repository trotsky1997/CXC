// SPDX-License-Identifier: Apache-2.0
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <limits>
#include <mutex>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace {
struct Gate {
    std::mutex mutex;
    std::condition_variable start, change;
    unsigned waiting = 0;
    bool released = false;
    unsigned guarded = 0;
    std::atomic<std::uint64_t> tickets{0};
    std::atomic<bool> failed{false};
};
constexpr unsigned jobs = 4, repeat = 1024;
}

int main()
{
    std::atomic_flag flag = ATOMIC_FLAG_INIT;
    if (flag.test() || flag.test_and_set(std::memory_order_acquire) || !flag.test_and_set())
        return 1;
    flag.clear(std::memory_order_release);
    if (flag.test())
        return 2;
    std::atomic<int> signed_count{std::numeric_limits<int>::max()};
    if (++signed_count != std::numeric_limits<int>::min() || --signed_count != std::numeric_limits<int>::max())
        return 3;
    Gate gate;
    const auto owner = std::this_thread::get_id();
    std::thread::id observed[jobs];
    std::vector<std::thread> threads;
    auto action = [&](unsigned index) {
        observed[index] = std::this_thread::get_id();
        {
            std::unique_lock lock(gate.mutex);
            ++gate.waiting;
            gate.change.notify_one();
            gate.start.wait(lock, [&] { return gate.released; });
            if (!lock.owns_lock()) gate.failed.store(true);
        }
        for (unsigned i = 0; i < repeat; ++i) {
            const auto ticket = gate.tickets.fetch_add(1, std::memory_order_relaxed);
            if (ticket >= jobs * repeat) gate.failed.store(true, std::memory_order_release);
            std::scoped_lock hold(gate.mutex);
            ++gate.guarded;
        }
    };
    for (unsigned i = 0; i < jobs; ++i)
        threads.emplace_back(action, i);
    {
        std::unique_lock lock(gate.mutex);
        gate.change.wait(lock, [&] { return gate.waiting == jobs; });
        for (unsigned i = 0; i < jobs; ++i) {
            if (observed[i] == owner || observed[i] == std::thread::id{} ||
                !threads[i].joinable() || !(observed[i] == threads[i].get_id()))
                return 4;
            for (unsigned j = 0; j < i; ++j)
                if (observed[j] == observed[i])
                    return 5;
        }
        gate.released = true;
        gate.start.notify_all();
    }
    for (auto& thread : threads) {
        std::thread joined(std::move(thread));
        joined.join();
        if (joined.joinable() || thread.joinable() || !(thread.get_id() == std::thread::id{}))
            return 6;
    }
    if (gate.guarded != jobs * repeat || gate.failed.load(std::memory_order_acquire))
        return 7;
    std::uint64_t expected = 0;
    if (gate.tickets.compare_exchange_strong(expected, 1) || expected != jobs * repeat)
        return 8;
    if (!gate.tickets.compare_exchange_strong(expected, 42, std::memory_order_acq_rel))
        return 9;
    std::unique_lock<std::mutex> free_lock;
    try { free_lock.lock(); return 10; }
    catch (const std::system_error& e) { if (e.code().value() != 1) return 11; }
    std::unique_lock<std::mutex> current(gate.mutex, std::defer_lock);
    if (!current.try_lock()) return 12;
    free_lock = std::move(current);
    if (!free_lock.owns_lock() || current.owns_lock() || free_lock.release() != &gate.mutex)
        return 13;
    std::lock_guard guard(gate.mutex, std::adopt_lock);
    return int(gate.tickets.load());
}
