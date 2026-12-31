// SPDX-License-Identifier: Apache-2.0
#include <chrono>
long elapsed(std::chrono::system_clock::time_point wall, std::chrono::steady_clock::time_point monotonic) {
    return (wall - monotonic).count();
}
