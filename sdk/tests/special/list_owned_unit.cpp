// SPDX-License-Identifier: Apache-2.0
#include <list>
#include <array>
#include <memory>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
int main() {
    static_assert(std::bidirectional_iterator<std::list<int>::iterator>);
    static_assert(std::is_same_v<std::iter_reference_t<std::list<int>::const_iterator>, const int&>);
    std::list<int> values{1, 3};
    auto saved = values.insert(std::next(values.begin()), 2);
    auto* address = std::addressof(*saved);
    values.push_front(0); values.emplace_back(4);
    expect(values == std::list<int>({0, 1, 2, 3, 4}));
    expect(values.erase(values.begin()) == values.begin());
    values.pop_back(); values.pop_front();
    expect(values == std::list<int>({2, 3}) && std::addressof(*saved) == address);
    values.insert(values.end(), 2, 5);
    std::array suffix{6, 7}, prefix{0, 1};
    values.append_range(suffix); values.prepend_range(prefix);
    expect(values.unique() == 1);
    expect(values == std::list<int>({0, 1, 2, 3, 5, 6, 7}));
    expect(values.remove(values.front()) == 1);
    expect(std::erase_if(values, [](int n) { return n % 2 != 0; }) == 4);
    expect(values == std::list<int>({2, 6}));
    values.reverse(); values.resize(4, 9); values.resize(5);
    expect(values == std::list<int>({6, 2, 9, 9, 0}));
    values.resize(1);
    const auto& readonly = values;
    expect(readonly.front() == 6 && readonly.back() == 6 && *readonly.rbegin() == 6);
    auto last = values.end(); --last;
    expect(last == values.begin());
    std::list<int>::const_iterator converted = values.begin();
    expect(converted == readonly.cbegin() && values.size() == 1);
    std::list<int> defaults(3);
    expect(defaults == std::list<int>({0, 0, 0}));
    std::list<int> repeated(2, 4);
    expect(repeated == std::list<int>({4, 4}));
    std::list ranged(std::from_range, suffix);
    expect(ranged == std::list<int>({6, 7}));
    auto copy = ranged;
    copy.front() = 8;
    expect(ranged.front() == 6 && copy.front() == 8);
    auto iterator = ranged.begin();
    auto moved = std::move(ranged);
    expect(ranged.empty() && *iterator == 6 && iterator == moved.begin());
    moved.swap(copy);
    expect(iterator == copy.begin() && moved.front() == 8 && copy.front() == 6);
    moved = copy;
    expect(moved == copy);
    moved.assign(2, 3);
    moved.assign_range(prefix);
    expect(moved == std::list<int>({0, 1}));
    moved.assign(moved.begin(), std::next(moved.begin()));
    expect(moved == std::list<int>({0}));
    std::list<int> allocator_case(suffix.begin(), suffix.end(), std::allocator<int>{});
    expect(allocator_case.get_allocator() == std::allocator<int>{});
    expect(std::erase(allocator_case, 6) == 1 && allocator_case.front() == 7);
    expect(std::list<int>({1}) < std::list<int>({2}));
    values.clear();
    expect(values.empty() && values.begin() == values.end());
    return runtime_unit::finish();
}
