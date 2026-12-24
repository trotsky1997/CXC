// SPDX-License-Identifier: Apache-2.0
#include <flat_set>
#include <array>
#include <type_traits>
#include "flat_test_support.hpp"
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
int main() {
    static_assert(std::is_same_v<std::flat_set<int>::reference, const int&>);
    static_assert(!std::is_assignable_v<decltype(*std::declval<std::flat_set<int>&>().begin()), int>);
    std::flat_set<int> values(std::vector<int>{4, 1, 4, 2, 3, 1});
    expect(values.size() == 4 && values.keys()[0] == 1 && values.keys()[3] == 4);
    auto duplicate = values.insert(3);
    expect(!duplicate.second && *duplicate.first == 3 && values.size() == 4);
    expect(values.emplace(5).second && *values.rbegin() == 5);
    expect(*values.lower_bound(0) == 1 && values.lower_bound(6) == values.end());
    expect(*values.upper_bound(3) == 4 && values.upper_bound(5) == values.end());
    auto equal = values.equal_range(3);
    expect(equal.second - equal.first == 1 && *equal.first == 3);
    expect(values.count(7) == 0 && values.contains(4));
    expect(values.erase(2) == 1 && values.erase(2) == 0);
    auto after = values.erase(values.find(3));
    expect(*after == 4 && values.size() == 3);
    values.insert(std::sorted_unique, {0, 2, 6});
    expect(values.size() == 6 && *values.begin() == 0 && *values.rbegin() == 6);
    expect(std::erase_if(values, [](int n) { return n % 2 == 0; }) == 4);
    expect(values.size() == 2 && values.keys()[0] == 1 && values.keys()[1] == 5);

    std::flat_set<int, std::greater<int>> descending({2, 4, 3, 4, 1});
    expect(*descending.begin() == 4 && *descending.lower_bound(3) == 3 && *descending.upper_bound(3) == 2);
    std::flat_set<int, flat_unit::transparent_less> transparent({3, 1, 2});
    expect(transparent.contains(flat_unit::probe{2}));
    expect(*transparent.lower_bound(flat_unit::probe{0}) == 1);
    expect(transparent.erase(flat_unit::probe{2}) == 1);

    std::array input{9, 8, 8, 7};
    std::flat_set from(std::from_range, input);
    expect(from.size() == 3 && *from.begin() == 7);
    std::flat_set tagged(std::sorted_unique, std::vector<int>{10, 11, 12});
    auto observer = tagged.begin() + 1;
    from.swap(tagged);
    expect(*observer == 11 && observer == from.begin() + 1);
    std::flat_set<int> moved(std::move(from));
    expect(from.empty() && *observer == 11 && observer == moved.begin() + 1);
    auto storage = std::move(moved).extract();
    expect(moved.empty() && storage.size() == 3 && storage[2] == 12);
    tagged.replace(std::vector<int>{20, 30});
    expect(tagged.size() == 2 && tagged.contains(30));
    tagged = {8, 2, 8};
    std::flat_set<int> copied(tagged);
    expect(copied == tagged);
    copied.erase(copied.begin(), copied.end());
    expect(copied.empty() && tagged.size() == 2);

    std::flat_set<flat_unit::move_key> move_only;
    flat_unit::move_key first(3), duplicate_key(3);
    expect(move_only.insert(std::move(first)).second && first.value == -1);
    expect(!move_only.insert(std::move(duplicate_key)).second && duplicate_key.value == 3);
    {
        std::flat_set<flat_unit::owned> lifetime;
        lifetime.emplace(4); lifetime.emplace(1); lifetime.emplace(4);
        expect(flat_unit::owned::live == 2);
        auto copy = lifetime;
        expect(flat_unit::owned::live == 4 && copy.size() == 2);
        lifetime.clear();
        expect(flat_unit::owned::live == 2);
    }
    expect(flat_unit::owned::live == 0);
    return runtime_unit::finish();
}
