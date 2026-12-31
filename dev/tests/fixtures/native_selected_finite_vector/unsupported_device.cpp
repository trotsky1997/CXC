// SPDX-License-Identifier: Apache-2.0
#include <vector>
// The selected vector admits ordinary records through alignment 16.
struct alignas(32) DeviceObservation { int stage; unsigned long count; };
int main() {
    std::vector<DeviceObservation> unavailable;
    return unavailable.empty() ? 0 : 1;
}
