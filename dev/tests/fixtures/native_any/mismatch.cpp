// SPDX-License-Identifier: Apache-2.0
#include <any>

int main() {
    std::any value(42);
    if (std::any_cast<long>(&value)) return 1;
    return std::any_cast<long>(value);
}
