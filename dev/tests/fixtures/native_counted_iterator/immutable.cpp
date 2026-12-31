// SPDX-License-Identifier: Apache-2.0
#include <iterator>
int main() {
    const int values[] = {1, 2};
    auto it = std::counted_iterator(values, 2);
    *it = 4;
}
