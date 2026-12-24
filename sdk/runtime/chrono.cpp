// SPDX-License-Identifier: Apache-2.0
#include "include/cx/chrono_clock.hpp"
#include "include/cx/clocks.hpp"

namespace {
static_assert(sizeof(long long) == 8 && sizeof(unsigned long long) == 8);
using ReadClock = bool (*)(unsigned long long*) noexcept;

CxChronoStatus read_clock(ReadClock read, long long* out) noexcept {
    if (!out) return CxChronoStatus::invalid_argument;
    unsigned long long count;
    if (!read(&count)) return CxChronoStatus::unavailable;
    if (count > 9223372036854775807ULL) return CxChronoStatus::out_of_range;
    *out = static_cast<long long>(count);
    return CxChronoStatus::success;
}
}

extern "C" CxChronoStatus cxcrt_chrono_system_read(long long* out) noexcept {
    return read_clock(cxcrt_realtime_ns, out);
}

extern "C" CxChronoStatus cxcrt_chrono_steady_read(long long* out) noexcept {
    return read_clock(cxcrt_monotonic_ns, out);
}

extern "C" CxChronoStatus cxcrt_chrono_from_seconds(long long seconds, long long* out) noexcept {
    if (!out) return CxChronoStatus::invalid_argument;
    long long count;
    if (__builtin_mul_overflow(seconds, 1000000000LL, &count))
        return CxChronoStatus::out_of_range;
    *out = count;
    return CxChronoStatus::success;
}

extern "C" long long cxcrt_chrono_system_count() noexcept {
    long long count;
    if (cxcrt_chrono_system_read(&count) != CxChronoStatus::success) __builtin_trap();
    return count;
}

extern "C" long long cxcrt_chrono_steady_count() noexcept {
    long long count;
    if (cxcrt_chrono_steady_read(&count) != CxChronoStatus::success) __builtin_trap();
    return count;
}
