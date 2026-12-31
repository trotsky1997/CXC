// SPDX-License-Identifier: Apache-2.0
#include <span>
#include <array>
int main() {
    std::span<int> invalid(std::array{1, 2, 3});
    return invalid.front();
}
