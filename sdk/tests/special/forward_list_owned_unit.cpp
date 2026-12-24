// SPDX-License-Identifier: Apache-2.0
#include <forward_list>
#include <array>
#include <memory>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
int main() {
    static_assert(std::forward_iterator<std::forward_list<int>::iterator>);
    static_assert(std::is_same_v<std::iter_reference_t<std::forward_list<int>::const_iterator>, const int&>);
    std::forward_list<int> values{1, 3};
    auto saved = values.insert_after(values.begin(), 2);
    auto* address = std::addressof(*saved);
    values.push_front(0);
    values.emplace_after(std::next(values.begin(), 3), 4);
    expect(values == std::forward_list<int>({0, 1, 2, 3, 4}));
    values.erase_after(values.before_begin()); values.pop_front();
    values.erase_after(values.begin());
    expect(values == std::forward_list<int>({2, 4}) && std::addressof(*saved) == address);
    auto last_inserted = values.insert_after(values.begin(), 2, 5);
    expect(*last_inserted == 5 && *std::next(last_inserted) == 4);
    std::array prefix{0, 1};
    values.prepend_range(prefix);
    expect(values.unique() == 1 && values == std::forward_list<int>({0, 1, 2, 5, 4}));
    expect(values.remove(values.front()) == 1);
    expect(std::erase_if(values, [](int n) { return n % 2 != 0; }) == 2);
    expect(values == std::forward_list<int>({2, 4}));
    values.reverse(); values.resize(4, 9); values.resize(5);
    expect(values == std::forward_list<int>({4, 2, 9, 9, 0}));
    values.resize(1);
    const auto& readonly = values;
    expect(readonly.front() == 4 && std::next(readonly.cbefore_begin()) == readonly.cbegin());
    std::forward_list<int>::const_iterator converted = values.begin();
    expect(converted == readonly.begin());
    expect(values.erase_after(values.begin(), values.end()) == values.end());
    expect(values.insert_after(values.before_begin(), {}) == values.before_begin());
    std::forward_list<int> defaults(3), repeated(2, 4);
    expect(defaults == std::forward_list<int>({0, 0, 0}) && repeated == std::forward_list<int>({4, 4}));
    std::forward_list ranged(std::from_range, prefix);
    auto copy = ranged;
    copy.front() = 8;
    expect(ranged.front() == 0 && copy.front() == 8);
    auto iterator = ranged.begin();
    auto moved = std::move(ranged);
    expect(ranged.empty() && iterator == moved.begin());
    moved.swap(copy);
    expect(iterator == copy.begin() && copy.front() == 0);
    moved = copy;
    moved.assign(3, 7); moved.assign_range(prefix);
    expect(moved == std::forward_list<int>({0, 1}));
    moved.assign(moved.begin(), std::next(moved.begin()));
    expect(moved == std::forward_list<int>({0}));
    std::forward_list<int> allocator_case(prefix.begin(), prefix.end(), std::allocator<int>{});
    expect(allocator_case.get_allocator() == std::allocator<int>{});
    expect(std::erase(allocator_case, 0) == 1 && allocator_case.front() == 1);
    expect(std::forward_list<int>({1}) < std::forward_list<int>({2}));
    values.clear();
    expect(values.empty() && values.begin() == values.end() && values.before_begin() != values.end());
    return runtime_unit::finish();
}
