// SPDX-License-Identifier: Apache-2.0
import std;

int main() {
    using namespace std::chrono;
    using namespace std::chrono_literals;
    static_assert(std::same_as<system_clock::duration, nanoseconds>);
    static_assert(std::same_as<steady_clock::duration, nanoseconds>);
    static_assert(std::same_as<high_resolution_clock, system_clock>);
    static_assert(steady_clock::is_steady && !system_clock::is_steady);
    static_assert(duration_cast<nanoseconds>(2ms).count() == 2000000);

    // The module exports actual public clocks, not only duration arithmetic.
    const auto first = steady_clock::now();
    const auto wall = system_clock::now();
    const auto high = high_resolution_clock::now();
    const auto second = steady_clock::now();
    if (second < first || wall.time_since_epoch().count() < 0 || high.time_since_epoch().count() < 0)
        return 1;
    if (system_clock::to_time_t(system_clock::from_time_t(-123)) != -123)
        return 2;
    const sys_seconds before_epoch(seconds(-2));
    const sys_time<nanoseconds> exact = time_point_cast<nanoseconds>(before_epoch);
    if (exact != system_clock::from_time_t(-2) || (exact + 1ms).time_since_epoch().count() != -1999000000LL)
        return 3;
    const time_point<steady_clock, milliseconds> rounded = time_point_cast<milliseconds>(second);
    if (time_point_cast<nanoseconds>(rounded) > second)
        return 4;
    return 0;
}
