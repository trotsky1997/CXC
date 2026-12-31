// SPDX-License-Identifier: Apache-2.0
#include <cmath>
int main() {
    if (std::lround(0.5f) != 1 || std::lround(-0.5f) != -1) return 1;
    if (std::lround(2.5) != 3 || std::lround(-2.5) != -3 || std::lround(7) != 7) return 2;
    if (std::lround(0x1.fffffffffffffffep-2L) != 0 || std::lround(-0.5L) != -1) return 3;
    return 42;
}
