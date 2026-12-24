// SPDX-License-Identifier: Apache-2.0
// Link the real runtime/chrono.cpp with these two deterministic raw services.
// This fixture does not replace the standard clock classes or the chrono ABI.
#include <chrono>
#include <cx/chrono.hpp>
#include <cx/clocks.hpp>

namespace {
unsigned long long realtime = 1700000000123456789ULL;
unsigned long long monotonic = 8000000001ULL;
bool realtime_available = true;
bool monotonic_available = true;
unsigned realtime_calls = 0;
unsigned monotonic_calls = 0;
}

extern "C" bool cxcrt_realtime_ns(unsigned long long* out) noexcept {
    ++realtime_calls;
    if (!realtime_available || !out) return false;
    *out = realtime;
    return true;
}
extern "C" bool cxcrt_monotonic_ns(unsigned long long* out) noexcept {
    ++monotonic_calls;
    if (!monotonic_available || !out) return false;
    *out = monotonic;
    return true;
}

#define EXPECT(condition) do { if (!(condition)) return 1; } while (false)

int main() {
    using namespace std::chrono;
    using cx::rt::clock_status;
    static_assert(steady_clock::is_steady && !system_clock::is_steady);
    static_assert(sizeof(system_clock::rep) == 8 && sizeof(steady_clock::rep) == 8);

    // Calls through the actual bundled std::chrono classes reach our raw service.
    const auto wall = system_clock::now();
    EXPECT(wall.time_since_epoch().count() == 1700000000123456789LL);
    const auto first = steady_clock::now();
    monotonic += 13;
    const auto second = steady_clock::now();
    EXPECT((second - first).count() == 13);
    EXPECT(first.time_since_epoch().count() == 8000000001LL);
    EXPECT(high_resolution_clock::now() == wall);
    EXPECT(realtime_calls == 2 && monotonic_calls == 2);

    realtime = 0;
    EXPECT(system_clock::now().time_since_epoch().count() == 0);
    realtime = 9223372036854775807ULL;
    EXPECT(system_clock::now() == system_clock::time_point::max());
    monotonic = 9223372036854775807ULL;
    EXPECT(steady_clock::now() == steady_clock::time_point::max());

    // A failed checked read must leave an existing caller value unchanged.
    auto wall_out = system_clock::time_point(nanoseconds(71));
    auto steady_out = steady_clock::time_point(nanoseconds(72));
    realtime = 9223372036854775808ULL;
    monotonic = 18446744073709551615ULL;
    EXPECT(cx::rt::try_system_clock_now(wall_out) == clock_status::out_of_range);
    EXPECT(cx::rt::try_steady_clock_now(steady_out) == clock_status::out_of_range);
    EXPECT(wall_out.time_since_epoch().count() == 71);
    EXPECT(steady_out.time_since_epoch().count() == 72);
    realtime_available = false;
    monotonic_available = false;
    EXPECT(cx::rt::try_system_clock_now(wall_out) == clock_status::unavailable);
    EXPECT(cx::rt::try_steady_clock_now(steady_out) == clock_status::unavailable);
    EXPECT(wall_out.time_since_epoch().count() == 71);
    EXPECT(steady_out.time_since_epoch().count() == 72);
    const auto wall_calls = realtime_calls;
    const auto steady_calls = monotonic_calls;
    EXPECT(cxcrt_chrono_system_read(nullptr) == clock_status::invalid_argument);
    EXPECT(cxcrt_chrono_steady_read(nullptr) == clock_status::invalid_argument);
    EXPECT(realtime_calls == wall_calls && monotonic_calls == steady_calls);

    EXPECT(system_clock::from_time_t(0) == system_clock::time_point{});
    EXPECT(system_clock::from_time_t(-2).time_since_epoch().count() == -2000000000LL);
    EXPECT(system_clock::to_time_t(system_clock::from_time_t(-2)) == -2);
    EXPECT(system_clock::to_time_t(system_clock::time_point(nanoseconds(-1500000000LL))) == -1);
    EXPECT(system_clock::to_time_t(system_clock::time_point(nanoseconds(1500000000LL))) == 1);
    EXPECT(time_point_cast<milliseconds>(wall).time_since_epoch().count() == 1700000000123LL);
    EXPECT(system_clock::from_time_t(9223372036LL).time_since_epoch().count() == 9223372036000000000LL);
    EXPECT(system_clock::from_time_t(-9223372036LL).time_since_epoch().count() == -9223372036000000000LL);

    long long count = 83;
    EXPECT(cxcrt_chrono_from_seconds(9223372037LL, &count) == clock_status::out_of_range && count == 83);
    EXPECT(cxcrt_chrono_from_seconds(-9223372037LL, &count) == clock_status::out_of_range && count == 83);
    EXPECT(cxcrt_chrono_from_seconds(1, nullptr) == clock_status::invalid_argument);
    EXPECT(cx::rt::try_system_clock_from_seconds(-9223372037LL, wall_out) == clock_status::out_of_range);
    EXPECT(wall_out.time_since_epoch().count() == 71);
    EXPECT(cx::rt::try_system_clock_from_seconds(-3, wall_out) == clock_status::success);
    EXPECT(wall_out == system_clock::from_time_t(-3));
    EXPECT(cxcrt_chrono_from_seconds(0, &count) == clock_status::success && count == 0);

    realtime_available = true;
    monotonic_available = true;
    realtime = 42;
    monotonic = 43;
    EXPECT(cx::rt::try_system_clock_now(wall_out) == clock_status::success);
    EXPECT(cx::rt::try_steady_clock_now(steady_out) == clock_status::success);
    EXPECT(wall_out.time_since_epoch().count() == 42 && steady_out.time_since_epoch().count() == 43);
    return 0;
}
