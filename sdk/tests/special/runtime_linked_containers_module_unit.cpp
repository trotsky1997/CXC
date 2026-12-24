// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"
int main() {
    std::list<int> values{3, 1, 2};
    values.sort();
    std::list<int> other{2, 4};
    values.merge(other);
    runtime_unit::expect(other.empty() && values.size() == 5 && values.front() == 1 && values.back() == 4);
    runtime_unit::expect(values.unique() == 1);
    std::forward_list<int> forward{3, 2, 1};
    forward.sort(); forward.reverse();
    runtime_unit::expect(forward.front() == 3);
    std::forward_list<int> added{4, 5};
    forward.splice_after(forward.before_begin(), added);
    runtime_unit::expect(added.empty() && forward.front() == 4);
    std::list<std::unique_ptr<int>> owned;
    owned.emplace_back(std::make_unique<int>(7));
    std::list<std::unique_ptr<int>> moved;
    moved.splice(moved.end(), owned);
    runtime_unit::expect(owned.empty() && *moved.front() == 7);
    std::queue<int, std::list<int>> queue;
    queue.push(1); queue.push(2); queue.pop();
    runtime_unit::expect(queue.front() == 2);
    return runtime_unit::finish();
}
