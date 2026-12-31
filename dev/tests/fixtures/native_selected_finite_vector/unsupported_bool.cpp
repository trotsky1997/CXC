// SPDX-License-Identifier: Apache-2.0
#include <vector>
int main() {
    std::vector<bool> unavailable;
    // Packed bit references cannot grant mutable contiguous bool storage.
    bool* elements = unavailable.data();
    return elements ? 0 : 1;
}
