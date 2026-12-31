// SPDX-License-Identifier: Apache-2.0
#include <cx/scalar_hash_core.hpp>
int main() {
    cx::rt::scalar_hash<double> hash{};
    return hash(1.5) != 0;
}
