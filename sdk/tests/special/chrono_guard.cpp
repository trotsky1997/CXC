// SPDX-License-Identifier: Apache-2.0
// Each recognized mode must trap. A missing or unknown mode returns normally,
// so a future expected-failure harness cannot accept an argument mistake.
#include <chrono>
#include <cx/clocks.hpp>

namespace { char mode = 0; }
extern "C" bool cxcrt_realtime_ns(unsigned long long* out) noexcept {
    if (!out || mode == 's') return false;
    *out = mode == 'r' ? 9223372036854775808ULL : 1000000000ULL;
    return true;
}
extern "C" bool cxcrt_monotonic_ns(unsigned long long* out) noexcept {
    if (!out || mode == 'm') return false;
    *out = 1000000000ULL;
    return true;
}

int main(int argc, char** argv) {
    if (argc != 2 || !argv[1] || !argv[1][0] || argv[1][1] != '\0') return 0;
    mode = argv[1][0];
    if (mode == 's' || mode == 'r')
        (void)std::chrono::system_clock::now();
    else if (mode == 'm')
        (void)std::chrono::steady_clock::now();
    else if (mode == 'p')
        (void)std::chrono::system_clock::from_time_t(9223372037LL);
    else if (mode == 'n')
        (void)std::chrono::system_clock::from_time_t(-9223372037LL);
    return 0;
}
