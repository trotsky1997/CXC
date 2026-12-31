// SPDX-License-Identifier: Apache-2.0
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <ratio>
#include <type_traits>

using namespace std::chrono;
using Third = std::ratio<-3, -9>;
using Sixth = std::ratio<1, 6>;
using Tick = duration<long, Third>;
static_assert(std::ratio_equal<std::ratio_add<Third, Sixth>, std::ratio<1, 2>>::value);
static_assert(std::ratio_equal<std::ratio_divide<std::nano, std::milli>, std::micro>::value);
static_assert(std::ratio_less<std::ratio<-1, 2>, Third>::value);
static_assert(steady_clock::is_steady && !system_clock::is_steady);
static_assert(std::is_same<std::common_type<seconds, microseconds>::type, microseconds>::value);
static_assert(duration_cast<microseconds>(milliseconds(-7)).count() == -7000);
static_assert(duration_cast<milliseconds>(nanoseconds(-1000001)).count() == -1);

int main()
{
    const auto start = steady_clock::now();
    const auto wall = system_clock::now();
    const auto end = start + std::max(milliseconds(15), milliseconds::zero());
    if (!(start < end) || end - start != milliseconds(15) ||
        !(end - milliseconds(15) == start) || system_clock::time_point{} >= wall)
        return 1;
    if (duration<double, std::milli>(microseconds(1250)).count() != 1.25 ||
        duration_cast<milliseconds>(duration<double>(-1.125)).count() != -1125)
        return 2;
    if (hours(1) / minutes(10) != 6 || 2 * seconds(7) / 4 != seconds(3) ||
        Tick(1) + duration<long, Sixth>(1) != milliseconds(500))
        return 3;
    if (ceil<milliseconds>(nanoseconds::min()).count() != -9223372036854L ||
        floor<milliseconds>(nanoseconds::max()).count() != 9223372036854L)
        return 4;
    using Stamp = time_point<steady_clock, microseconds>;
    Stamp t(microseconds(1789));
    if (time_point_cast<milliseconds>(t).time_since_epoch() != milliseconds(1) ||
        floor<milliseconds>(t).time_since_epoch() != milliseconds(1) ||
        ceil<milliseconds>(t).time_since_epoch() != milliseconds(2))
        return 5;
    for (long i = -10000; i <= 10000; ++i) {
        const microseconds us(i);
        if (duration_cast<milliseconds>(us).count() != i / 1000 ||
            floor<milliseconds>(us).count() != i / 1000 - (i % 1000 < 0) ||
            ceil<milliseconds>(us).count() != i / 1000 + (i % 1000 > 0) ||
            duration_cast<milliseconds>(Tick(i)).count() != i * 1000 / 3)
            return 6;
    }
    const auto elapsed = steady_clock::now() - start;
    if (elapsed < nanoseconds::zero())
        return 7;
    const long long sample[] = { duration_cast<nanoseconds>(start.time_since_epoch()).count(),
                                 duration_cast<nanoseconds>(wall.time_since_epoch()).count() };
    auto* out = std::fopen("clock.samples", "wb");
    if (!out || std::fwrite(sample, sizeof sample, 1, out) != 1 || std::fclose(out))
        return 8;
    return 42;
}
