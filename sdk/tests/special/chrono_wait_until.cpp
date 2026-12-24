// SPDX-License-Identifier: Apache-2.0
#ifdef AS_MODULE
import std;
#else
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <ratio>
#endif

namespace {
using std::cv_status;
using namespace std::chrono;
constexpr long long lowest_count = -9223372036854775807LL - 1;
constexpr long long highest_count = 9223372036854775807LL;

struct ManualClock {
    using rep = long long;
    using period = std::nano;
    using duration = std::chrono::duration<rep, period>;
    using time_point = std::chrono::time_point<ManualClock>;
    static constexpr bool is_steady = false;
    static inline rep count = 0;
    static time_point now() noexcept { return time_point(duration(count)); }
};

// Notify while unlock() is called, after the real CV has enrolled its waiter.
// No thread, scheduler delay, or latency threshold is required for these cases.
struct ControlledLock {
    std::condition_variable_any& cv;
    unsigned unlocks = 0;
    unsigned locks = 0;
    bool held = true;
    long long step = 0;
    void lock() { held = true; ++locks; }
    void unlock() {
        held = false;
        ++unlocks;
        ManualClock::count += step;
        cv.notify_one();
    }
};

bool absolute_status() {
    std::condition_variable_any cv;
    ControlledLock held{cv};
    ManualClock::count = 10;
    auto end = ManualClock::time_point(nanoseconds(10));
    if (cv.wait_until(held, end) != cv_status::timeout || !held.held || held.unlocks != 1 || held.locks != 1)
        return false;
    end = ManualClock::time_point(nanoseconds(30));
    // An early notification is not a timeout against the caller's clock.
    if (cv.wait_until(held, end) != cv_status::no_timeout || !held.held || held.unlocks != 2)
        return false;
    held.step = 20;
    if (cv.wait_until(held, end) != cv_status::timeout || !held.held || held.unlocks != 3)
        return false;
    return held.locks == held.unlocks;
}

bool predicate_deadline() {
    std::condition_variable_any cv;
    ControlledLock held{cv};
    ManualClock::count = 100;
    auto end = ManualClock::time_point(nanoseconds(110));
    if (!cv.wait_until(held, end, [] { return true; }) || held.unlocks != 0)
        return false;
    held.step = 3;
    bool predicate_saw_lock = true;
    const bool timed_out = !cv.wait_until(held, end, [&] {
        predicate_saw_lock = predicate_saw_lock && held.held;
        return false;
    });
    // All wakes share the original absolute end; advancing 3 ticks needs four.
    if (!timed_out || !predicate_saw_lock || held.unlocks != 4 || ManualClock::count != 112)
        return false;
    ManualClock::count = 120;
    held.step = 5;
    end = ManualClock::time_point(nanoseconds(125));
    // The predicate is checked again after a timeout and after relocking.
    const bool won_at_timeout = cv.wait_until(held, end, [&] {
        return held.held && ManualClock::count == 125;
    });
    return won_at_timeout && held.unlocks == 5 && held.locks == 5 && held.held;
}

bool wide_deadlines() {
    std::condition_variable_any cv;
    ControlledLock held{cv};
    ManualClock::count = lowest_count;
    if (cv.wait_until(held, ManualClock::time_point(nanoseconds(highest_count))) != cv_status::no_timeout)
        return false;
    ManualClock::count = highest_count;
    if (cv.wait_until(held, ManualClock::time_point(nanoseconds(lowest_count))) != cv_status::timeout)
        return false;
    using CoarsePoint = time_point<ManualClock, hours>;
    ManualClock::count = lowest_count;
    // Converting both integral epochs to a common nanosecond rep would overflow.
    if (cv.wait_until(held, CoarsePoint(hours(highest_count))) != cv_status::no_timeout)
        return false;
    using Fractional = duration<double, std::nano>;
    ManualClock::count = 10;
    held.step = 1;
    if (cv.wait_until(held, time_point<ManualClock, Fractional>(Fractional(10.25))) != cv_status::timeout)
        return false;
    return held.held && held.locks == 4 && held.unlocks == 4;
}

template<class Condition>
bool public_clock_waits() {
    Condition cv;
    std::mutex guard;
    std::unique_lock held(guard);
    const auto past = steady_clock::now() - nanoseconds(1);
    if (cv.wait_until(held, past) != cv_status::timeout || !held.owns_lock() || held.mutex() != &guard)
        return false;
    if (cv.wait_until(held, past, [] { return false; }) || !held.owns_lock())
        return false;
    if (!cv.wait_until(held, past, [] { return true; }) || !held.owns_lock())
        return false;
    if (cv.wait_until(held, system_clock::from_time_t(-1)) != cv_status::timeout || !held.owns_lock())
        return false;
    return true;
}
}

int main() {
    if (!absolute_status()) return 1;
    if (!predicate_deadline()) return 2;
    if (!wide_deadlines()) return 3;
    if (!public_clock_waits<std::condition_variable>()) return 4;
    if (!public_clock_waits<std::condition_variable_any>()) return 5;
    return 0;
}
