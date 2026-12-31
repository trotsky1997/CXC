// SPDX-License-Identifier: Apache-2.0
#include <atomic>
using Callback = void (*)();
void copy() {
    std::atomic<Callback> value{};
    std::atomic<Callback> other(value);
}
