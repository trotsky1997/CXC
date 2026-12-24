// SPDX-License-Identifier: Apache-2.0
// This package selects the installed freestanding SDK's own <functional>.
#include <functional>
int alive = 0;
struct Add {
    int bias;
    explicit Add(int amount) : bias(amount) { ++alive; }
    Add(const Add& other) : bias(other.bias) { ++alive; }
    ~Add() { --alive; }
    int operator()(int value) const { return value + bias; }
};
int main() {
    for (int i = 0; i < 300; ++i) {
        Add source(2);
        std::function<int(int)> first(source);
        std::function<int(int)> copy(first);
        std::function<int(int)> moved(static_cast<std::function<int(int)>&&>(copy));
        if (copy || first(40) != 42 || moved(40) != 42) return 1;
        first = nullptr;
        if (first || alive != 2) return 2;
    }
    return alive == 0 ? 42 : 3;
}
