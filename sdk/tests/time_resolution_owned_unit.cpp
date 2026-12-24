// SPDX-License-Identifier: Apache-2.0
#include <cx/time_resolution.hpp>
#include <cassert>

int main()
{
    using namespace cx::calendar;
    std::timespec resolution{};
    assert(cx_timespec_getres(&resolution, TIME_UTC) == TIME_UTC);
    assert(resolution.tv_sec >= 0);
    assert(resolution.tv_nsec >= 0 && resolution.tv_nsec < 1000000000L);
    assert(resolution.tv_sec != 0 || resolution.tv_nsec != 0);

    const std::timespec sentinel{17, 23};
    resolution = sentinel;
    assert(cx_timespec_getres(&resolution, 0) == 0);
    assert(resolution.tv_sec == sentinel.tv_sec && resolution.tv_nsec == sentinel.tv_nsec);
    assert(cx_timespec_getres(nullptr, TIME_UTC) == 0);

    assert(cx_clock_getres(native_clock::realtime, nullptr) == time_status::invalid);
    assert(cx_clock_getres(static_cast<native_clock>(-1), &resolution) == time_status::invalid);
    assert(resolution.tv_sec == sentinel.tv_sec && resolution.tv_nsec == sentinel.tv_nsec);

    const auto status = cx_clock_getres(native_clock::monotonic, &resolution);
#if (defined(__linux__) && defined(__x86_64__)) || defined(_WIN32)
    assert(status == time_status::ok);
    assert(resolution.tv_sec >= 0);
    assert(resolution.tv_nsec >= 0 && resolution.tv_nsec < 1000000000L);
    assert(resolution.tv_sec != 0 || resolution.tv_nsec != 0);
#else
    assert(status == time_status::unavailable);
    assert(resolution.tv_sec == sentinel.tv_sec && resolution.tv_nsec == sentinel.tv_nsec);
#endif
}
