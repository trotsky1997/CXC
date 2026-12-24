// SPDX-License-Identifier: Apache-2.0
import std;
#include "runtime_ieee_test.hpp"
int main() {
    std::flat_set<int> keys(std::sorted_unique, std::vector<int>{1, 3});
    keys.insert(2);
    runtime_unit::expect(keys.size() == 3 && *keys.lower_bound(2) == 2);
    std::flat_map<int, std::unique_ptr<int>> values;
    values.try_emplace(3, std::make_unique<int>(30));
    values.try_emplace(1, std::make_unique<int>(10));
    auto row = *values.begin();
    *row.second = 11;
    runtime_unit::expect(row.first == 1 && *values.at(1) == 11);
    auto moved = std::move(values);
    runtime_unit::expect(values.empty() && moved.size() == 2);
    auto storage = std::move(moved).extract();
    std::flat_map<int, std::unique_ptr<int>> restored(std::sorted_unique,
        std::move(storage.keys), std::move(storage.values));
    runtime_unit::expect(restored.begin()->first == 1 && *restored.rbegin()->second == 30);
    return runtime_unit::finish();
}
