// SPDX-License-Identifier: Apache-2.0
#pragma once

// Narrow standalone chrono ABI. Counts use signed 64-bit nanoseconds, matching
// the bundled chrono clock durations. A failed read leaves its output alone.
enum class CxChronoStatus : unsigned {
    success = 0,
    unavailable = 1,
    out_of_range = 2,
    invalid_argument = 3
};
extern "C" CxChronoStatus cxcrt_chrono_system_read(long long*) noexcept;
extern "C" CxChronoStatus cxcrt_chrono_steady_read(long long*) noexcept;
extern "C" CxChronoStatus cxcrt_chrono_from_seconds(long long, long long*) noexcept;

// std::chrono::now() has no error result. These entry points fail fast when an
// OS value is unavailable or cannot fit its duration, rather than inventing an
// epoch value or wrapping a deadline. The checked read ABI remains available.
extern "C" long long cxcrt_chrono_system_count() noexcept;
extern "C" long long cxcrt_chrono_steady_count() noexcept;
