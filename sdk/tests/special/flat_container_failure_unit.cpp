// SPDX-License-Identifier: Apache-2.0
#include <flat_map>
#include <flat_set>
#include "flat_test_support.hpp"
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
int main() {
    using flat_unit::owned;
    {
        std::flat_set<owned> values;
        values.emplace(3); values.emplace(1); values.emplace(2);
        values.erase(values.begin());
        expect(owned::live == 2);
        std::flat_set<owned> moved(std::move(values));
        expect(values.empty() && moved.size() == 2 && owned::live == 2);
    }
    expect(owned::live == 0);
    {
        std::flat_map<int, owned> source;
        source.try_emplace(2, 20); source.try_emplace(1, 10);
        std::flat_map<int, owned> destination;
        destination.try_emplace(9, 90);
        destination = std::move(source);
        expect(source.empty() && destination.size() == 2 && owned::live == 2);
        destination.erase(destination.begin(), destination.end());
        expect(owned::live == 0 && destination.keys().size() == destination.values().size());
    }
#if defined(__cpp_exceptions)
    {
        std::flat_map<int, owned> values;
        values.try_emplace(1, 10);
        owned::reject_value = 77;
        bool caught = false;
        try { values.try_emplace(2, 77); } catch (int code) { caught = code == 7; }
        owned::reject_value = -1;
        expect(caught && values.size() == 1 && values.at(1).value == 10);
        expect(values.keys().size() == values.values().size() && owned::live == 1);
        owned::copies_before_throw = 0;
        caught = false;
        try { auto copy = values; static_cast<void>(copy); } catch (int code) { caught = code == 8; }
        owned::copies_before_throw = -1;
        expect(caught && values.at(1).value == 10 && owned::live == 1);
    }
    expect(owned::live == 0);
    {
        std::flat_set<owned> values;
        values.emplace(1); values.emplace(2); values.emplace(3);
        owned::copies_before_throw = 1;
        bool caught = false;
        try { auto copy = values; static_cast<void>(copy); } catch (int code) { caught = code == 8; }
        owned::copies_before_throw = -1;
        expect(caught && values.size() == 3 && owned::live == 3);
    }
    expect(owned::live == 0);
    {
        using Set = std::flat_set<int, flat_unit::failing_less>;
        Set values{1, 3};
        int additions[]{2, 4};
        flat_unit::failing_less::comparisons_before_throw = 0;
        bool caught = false;
        try { values.insert(additions, additions + 2); } catch (int code) { caught = code == 9; }
        flat_unit::failing_less::comparisons_before_throw = -1;
        expect(caught && values.empty());
        values.insert(5);
        expect(values.contains(5));
    }
    {
        using Map = std::flat_map<int, owned, flat_unit::failing_less>;
        Map values;
        values.try_emplace(1, 10);
        std::pair<int, owned> additions[]{ {2, owned(20)}, {3, owned(30)} };
        flat_unit::failing_less::comparisons_before_throw = 0;
        bool caught = false;
        try { values.insert(additions, additions + 2); } catch (int code) { caught = code == 9; }
        flat_unit::failing_less::comparisons_before_throw = -1;
        expect(caught && values.empty() && values.keys().size() == values.values().size());
        expect(owned::live == 2);
        values.try_emplace(4, 40);
        expect(values.at(4).value == 40);
    }
    expect(owned::live == 0);
#endif
    return runtime_unit::finish();
}
