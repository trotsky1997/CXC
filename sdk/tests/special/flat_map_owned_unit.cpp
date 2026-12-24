// SPDX-License-Identifier: Apache-2.0
#include <flat_map>
#include <array>
#include <memory>
#include <type_traits>
#include "flat_test_support.hpp"
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
int main() {
    using Map = std::flat_map<int, int>;
    static_assert(std::is_same_v<Map::reference, std::pair<const int&, int&>>);
    static_assert(std::is_same_v<Map::const_reference, std::pair<const int&, const int&>>);
    static_assert(!std::is_assignable_v<decltype(std::declval<Map::iterator>()->first), int>);
    static_assert(std::is_assignable_v<decltype((std::declval<Map::iterator>()->second)), int>);
    Map values(std::vector<int>{3, 1, 3, 2}, std::vector<int>{30, 10, 31, 20});
    expect(values.size() == 3 && values.keys().size() == values.values().size());
    expect(values.at(1) == 10 && values.at(3) == 30);
    auto [position, inserted] = values.try_emplace(4, 40);
    expect(inserted && position->first == 4 && position->second == 40);
    position->second = 41;
    expect(values.at(4) == 41);
    auto first = values.begin();
    auto proxy = first[1];
    proxy.second = 21;
    expect(values.at(2) == 21 && (values.end() - first) == 4);
    Map::const_iterator readonly = first;
    expect(readonly == values.cbegin() && readonly < values.cend());
    expect(values.rbegin()->first == 4 && (2 + first)->first == 3);
    const auto& const_values = values;
    expect(const_values.rbegin()->second == 41 && const_values.at(2) == 21);
    expect(values.lower_bound(0) == values.begin() && values.lower_bound(5) == values.end());
    expect(values.upper_bound(2)->first == 3 && values.equal_range(2).second - values.equal_range(2).first == 1);
    expect(values.count(4) == 1 && !values.contains(7));
    expect(!values.insert_or_assign(2, 22).second && values.at(2) == 22);
    expect(values.insert_or_assign(5, 50).second);
    values[6] = 60;
    expect(values.size() == 6 && values.at(6) == 60);
    expect(values.erase(4) == 1 && values.erase(4) == 0);
    auto after = values.erase(values.find(2));
    expect(after->first == 3 && values.keys().size() == values.values().size());
    values.insert(std::sorted_unique, {{0, 0}, {2, 200}, {7, 70}});
    expect(values.at(2) == 200 && values.size() == 7);
    expect(std::erase_if(values, [](Map::reference row) { return row.first % 2 == 0; }) == 3);
    expect(values.size() == 4 && values.at(3) == 30);

    std::flat_map<int, int, flat_unit::transparent_less> transparent({{4, 40}, {1, 10}});
    expect(transparent.find(flat_unit::probe{4})->second == 40);
    expect(transparent.upper_bound(flat_unit::probe{1})->first == 4);
    expect(transparent.erase(flat_unit::probe{1}) == 1);
    std::flat_map<int, int, std::greater<int>> descending({{1, 10}, {3, 30}, {2, 20}});
    expect(descending.begin()->first == 3 && descending.lower_bound(2)->first == 2);
    std::array input{std::pair{9, 90}, std::pair{8, 80}, std::pair{9, 91}};
    std::flat_map ranged(std::from_range, input);
    expect(ranged.size() == 2 && ranged.at(9) == 90);

    Map tagged(std::sorted_unique, std::vector<int>{10, 11}, std::vector<int>{100, 110});
    auto observer = tagged.begin() + 1;
    ranged.swap(tagged);
    expect(observer == ranged.begin() + 1 && observer->second == 110);
    Map moved(std::move(ranged));
    expect(ranged.empty() && observer == moved.begin() + 1 && observer->first == 11);
    auto storage = std::move(moved).extract();
    expect(moved.empty() && storage.keys.size() == 2 && storage.values[1] == 110);
    tagged.replace(std::move(storage.keys), std::move(storage.values));
    expect(tagged.size() == 2 && tagged.at(10) == 100);
    auto copy = tagged;
    copy.erase(copy.cbegin(), copy.cend());
    expect(copy.empty() && tagged.size() == 2);
    tagged = {{7, 70}, {2, 20}, {7, 71}};
    expect(tagged.size() == 2 && tagged.at(7) == 70);

    {
        std::flat_map<int, flat_unit::owned> lifetime;
        lifetime.try_emplace(1, 10);
        const auto before = flat_unit::owned::constructed;
        expect(!lifetime.try_emplace(1, 99).second && flat_unit::owned::constructed == before);
        lifetime.try_emplace(2, 20);
        auto owned_copy = lifetime;
        expect(flat_unit::owned::live == 4 && owned_copy.at(1).value == 10);
        lifetime.insert_or_assign(1, flat_unit::owned(12));
        expect(lifetime.at(1).value == 12);
    }
    expect(flat_unit::owned::live == 0);
    std::flat_map<flat_unit::move_key, std::unique_ptr<int>> move_only;
    move_only.try_emplace(flat_unit::move_key(1), std::make_unique<int>(10));
    flat_unit::move_key duplicate_key(1);
    auto duplicate_value = std::make_unique<int>(20);
    auto duplicate = move_only.try_emplace(std::move(duplicate_key), std::move(duplicate_value));
    expect(!duplicate.second && duplicate_key.value == 1 && duplicate_value && *duplicate_value == 20);
    auto moved_owned = std::move(move_only);
    expect(move_only.empty() && *moved_owned.begin()->second == 10);
    return runtime_unit::finish();
}
