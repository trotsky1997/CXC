// SPDX-License-Identifier: Apache-2.0
#include <future>
int main() {
    std::promise<int> value;
    std::promise<int> duplicate(value);
}
