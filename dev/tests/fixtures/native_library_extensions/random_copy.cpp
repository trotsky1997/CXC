// SPDX-License-Identifier: Apache-2.0
#include <random>
void copy() {
    std::random_device value;
    std::random_device other(value);
}
