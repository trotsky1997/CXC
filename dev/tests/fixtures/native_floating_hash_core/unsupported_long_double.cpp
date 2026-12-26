// SPDX-License-Identifier: Apache-2.0
#include <cx/floating_hash_core.hpp>
int main() {
    cx::rt::scalar_hash<long double> hash{};
    return hash(1.5L) != 0;
}
