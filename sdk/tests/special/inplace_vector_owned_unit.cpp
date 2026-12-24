// SPDX-License-Identifier: Apache-2.0
#include <inplace_vector>
#include <array>
#include <cstdint>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
int main() {
    using Values = std::inplace_vector<int, 12>;
    static_assert(Values::capacity() == 12 && Values::max_size() == 12);
    static_assert(std::contiguous_iterator<Values::iterator>);
    static_assert(std::is_same_v<decltype(std::declval<Values&>().try_push_back(1)), std::optional<int&>>);
    Values values{1, 4};
    auto* address = values.data();
    const auto object_first = reinterpret_cast<std::uintptr_t>(&values);
    const auto object_last = object_first + sizeof(values);
    const auto storage = reinterpret_cast<std::uintptr_t>(address);
    expect(storage >= object_first && storage + values.capacity() * sizeof(int) <= object_last);
    auto position = values.insert(values.begin() + 1, 2);
    expect(*position == 2 && values.size() == 3);
    values.emplace(values.begin() + 2, 3);
    expect(values == Values({1, 2, 3, 4}));
    values.insert(values.begin(), 2, 0);
    expect(values == Values({0, 0, 1, 2, 3, 4}));
    std::array extra{5, 6};
    values.append_range(extra);
    auto after = values.erase(values.begin() + 1, values.begin() + 3);
    expect(*after == 2 && values == Values({0, 2, 3, 4, 5, 6}));
    after = values.erase(values.begin() + 2);
    expect(*after == 4 && values.size() == 5);
    expect(std::erase_if(values, [](int n) { return n % 2 != 0; }) == 1);
    expect(values == Values({0, 2, 4, 6}));
    expect(std::erase(values, 4) == 1 && values == Values({0, 2, 6}));

    values = {1, 2, 3};
    values.insert(values.begin() + 1, values.back());
    expect(values == Values({1, 3, 2, 3}));
    values.insert(values.end(), values.begin(), values.begin() + 2);
    expect(values == Values({1, 3, 2, 3, 1, 3}));
    values.assign(values.begin() + 1, values.end() - 1);
    expect(values == Values({3, 2, 3, 1}));
    values.resize(2);
    values.resize(4, values.front());
    values.resize(6);
    expect(values == Values({3, 2, 3, 3, 0, 0}));
    expect(values.at(1) == 2 && values.front() == 3 && values.back() == 0);
    expect(*values.rbegin() == 0 && values.end() - values.begin() == 6);
    const auto& readonly = values;
    expect(readonly.cbegin() + 6 == readonly.cend() && readonly.crend() - readonly.crbegin() == 6);
    expect(values.erase(values.end(), values.end()) == values.end());
    expect(values.insert(values.end(), {}) == values.end());
    expect(values.data() == address);
    Values::reserve(12); Values::shrink_to_fit();

    Values other{8, 9};
    values.swap(other);
    expect(values == Values({8, 9}) && other == Values({3, 2, 3, 3, 0, 0}));
    expect(values.data() == address && values.data() != other.data());
    auto copy = other;
    copy[0] = 7;
    expect(other[0] == 3 && copy[0] == 7);
    copy = values;
    expect(copy == values);
    copy.assign(3, 4);
    expect(copy == Values({4, 4, 4}));
    copy.assign_range(extra);
    expect(copy == Values({5, 6}));
    Values from(std::from_range, extra);
    expect(from == copy);
    values.clear();
    auto result = values.try_emplace_back(11);
    expect(result && std::addressof(*result) == values.data());
    *result = 12;
    expect(values[0] == 12 && values.size() == 1);
    values.pop_back();
    expect(values.empty() && values.data() == address);
    return runtime_unit::finish();
}
