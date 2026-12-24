// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"
int main() {
    std::stack<int> lifo;
    lifo.emplace(1); lifo.push(2); lifo.pop();
    runtime_unit::expect(lifo.top() == 1);
    std::queue<int> fifo;
    fifo.push(1); fifo.emplace(2); fifo.pop();
    runtime_unit::expect(fifo.front() == 2 && fifo.back() == 2);
    std::array input{5, 1, 5, 3};
    std::priority_queue<int> maximum(std::from_range, input);
    runtime_unit::expect(maximum.top() == 5 && maximum.size() == 4);
    maximum.pop();
    runtime_unit::expect(maximum.top() == 5);
    std::priority_queue<int, std::vector<int>, std::greater<int>> minimum;
    minimum.push_range(input);
    runtime_unit::expect(minimum.top() == 1);
    std::stack<std::unique_ptr<int>> owned;
    owned.emplace(std::make_unique<int>(7));
    runtime_unit::expect(*owned.top() == 7);
    return runtime_unit::finish();
}
