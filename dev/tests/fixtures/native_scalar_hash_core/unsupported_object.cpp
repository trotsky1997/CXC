// SPDX-License-Identifier: Apache-2.0
#include <cx/scalar_hash_core.hpp>
struct TextView { const char* data; };
int main() {
    cx::rt::scalar_hash<TextView> hash{};
    TextView word{"owned separately"};
    return hash(word) != 0;
}
