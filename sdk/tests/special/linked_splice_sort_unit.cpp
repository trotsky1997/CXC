// SPDX-License-Identifier: Apache-2.0
#include <list>
#include <forward_list>
#include <memory>
#include "linked_container_test_support.hpp"
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
template<class R, std::size_t N> void ids(const R& range, const int (&expected)[N]) {
    std::size_t index = 0;
    for (const auto& item : range) { expect(index < N); if (index < N) expect(item.id == expected[index]); ++index; }
    expect(index == N);
}
int main() {
    using linked_unit::immovable;
    {
        std::list<immovable> values;
        values.emplace_back(2, 0); values.emplace_back(1, 1); values.emplace_back(2, 2); values.emplace_back(1, 3);
        auto saved = values.begin(); auto* address = std::addressof(*saved);
        values.sort(linked_unit::key_less{});
        ids(values, {1, 3, 0, 2});
        expect(std::addressof(*saved) == address && saved->id == 0 && immovable::live == 4);
        std::list<immovable> other;
        other.emplace_back(1, 4); other.emplace_back(2, 5);
        auto incoming = other.begin();
        values.merge(other, linked_unit::key_less{});
        ids(values, {1, 3, 4, 0, 2, 5});
        expect(other.empty() && incoming->id == 4 && immovable::live == 6);
        std::list<immovable> moved;
        moved.splice(moved.end(), values, incoming);
        expect(moved.front().id == 4 && values.size() == 5 && std::addressof(*saved) == address);
        auto range_end = std::next(values.begin(), 2);
        moved.splice(moved.end(), values, values.begin(), range_end);
        ids(moved, {4, 1, 3}); ids(values, {0, 2, 5});
        values.splice(values.begin(), values, values.begin());
        values.reverse(); ids(values, {5, 2, 0});
        moved.splice(moved.end(), std::move(values));
        expect(values.empty() && moved.size() == 6 && saved->id == 0);
    }
    expect(immovable::live == 0);
    {
        std::forward_list<immovable> values;
        auto tail = values.before_begin();
        tail = values.emplace_after(tail, 2, 6); auto saved = tail; auto* address = std::addressof(*saved);
        tail = values.emplace_after(tail, 1, 7); tail = values.emplace_after(tail, 2, 8); values.emplace_after(tail, 1, 9);
        values.sort(linked_unit::key_less{});
        ids(values, {7, 9, 6, 8});
        std::forward_list<immovable> other;
        tail = other.emplace_after(other.before_begin(), 1, 10); other.emplace_after(tail, 2, 11);
        auto incoming = other.begin();
        values.merge(other, linked_unit::key_less{});
        ids(values, {7, 9, 10, 6, 8, 11});
        expect(other.empty() && incoming->id == 10 && std::addressof(*saved) == address);
        std::forward_list<immovable> moved;
        moved.splice_after(moved.before_begin(), values, values.before_begin());
        ids(moved, {7}); ids(values, {9, 10, 6, 8, 11});
        moved.splice_after(moved.begin(), values, values.before_begin(), saved);
        ids(moved, {7, 9, 10}); ids(values, {6, 8, 11});
        values.splice_after(values.before_begin(), values, values.before_begin());
        values.reverse(); ids(values, {11, 8, 6});
        moved.splice_after(std::next(moved.begin(), 2), std::move(values));
        expect(values.empty() && std::distance(moved.begin(), moved.end()) == 6 && saved->id == 6);
    }
    expect(immovable::live == 0);
    std::list<int> rotate{1, 2, 3, 4};
    rotate.splice(rotate.end(), rotate, rotate.begin(), std::next(rotate.begin(), 2));
    expect(rotate == std::list<int>({3, 4, 1, 2}));
    std::forward_list<int> shift{1, 2, 3, 4};
    shift.splice_after(std::next(shift.begin(), 3), shift, shift.before_begin(), std::next(shift.begin(), 2));
    expect(shift == std::forward_list<int>({3, 4, 1, 2}));
    return runtime_unit::finish();
}
