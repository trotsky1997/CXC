// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"
constexpr std::inplace_vector<int, 0> empty;
static_assert(empty.empty() && empty.size() == 0);
int main() {
    std::inplace_vector<int, 4> values{1, 3};
    auto added = values.try_emplace_back(4);
    runtime_unit::expect(added && *added == 4);
    *added = 40;
    added.reset();
    values.emplace(values.begin() + 1, 2);
    runtime_unit::expect(values.size() == 4 && !values.try_push_back(5));
    // Insertion invalidates old suffix references; borrow the current back.
    auto current = std::optional<int&>(values.back());
    *current = 4;
    runtime_unit::expect(values[0] == 1 && values[1] == 2 && values[2] == 3 && values[3] == 4);
    runtime_unit::expect(std::erase_if(values, [](int n) { return n % 2 == 0; }) == 2);
    return runtime_unit::finish();
}
