// SPDX-License-Identifier: Apache-2.0
#include <vector>
struct DeviceObservation { int stage; unsigned long count; };
int main() {
    std::vector<DeviceObservation> unavailable;
    return unavailable.empty() ? 0 : 1;
}
