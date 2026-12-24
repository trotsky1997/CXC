// SPDX-License-Identifier: Apache-2.0
#include <list>
#include <forward_list>
#include <stack>
#include <queue>
#include <cstdint>
#include <type_traits>
#include "linked_container_test_support.hpp"
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
using linked_unit::owned;
static_assert(!std::is_copy_constructible_v<std::list<linked_unit::immovable>>);
static_assert(!std::is_copy_constructible_v<std::forward_list<linked_unit::immovable>>);
template<class Sequence> void lifetime_and_failure() {
    Sequence values;
    values.emplace_front(2, 2); values.emplace_front(1, 1); values.emplace_front(1, 0);
    expect(owned::live == 3);
    expect(values.remove(values.front()) == 2 && values.front().key == 2 && owned::live == 1);
    auto copy = values;
    expect(owned::live == 2);
    auto moved = std::move(copy);
    expect(copy.empty() && owned::live == 2);
#if defined(__cpp_exceptions)
    owned::constructions_before_throw = 0;
    bool caught = false;
    try { values.emplace_front(3, 3); } catch (int code) { caught = code == 31; }
    owned::constructions_before_throw = -1;
    expect(caught && values.front().key == 2 && owned::live == 2);
    owned::copies_before_throw = 0;
    caught = false;
    try { auto failed = values; static_cast<void>(failed); } catch (int code) { caught = code == 32; }
    owned::copies_before_throw = -1;
    expect(caught && owned::live == 2);
    owned::copies_before_throw = 1;
    caught = false;
    try { values.resize(4, values.front()); } catch (int code) { caught = code == 32; }
    owned::copies_before_throw = -1;
    expect(caught && std::distance(values.begin(), values.end()) == 1 && owned::live == 2);
    values.emplace_front(4, 4); values.emplace_front(3, 3);
    int comparisons = 1;
    caught = false;
    try { values.sort(linked_unit::throwing_less{&comparisons}); } catch (int code) { caught = code == 33; }
    expect(caught && std::distance(values.begin(), values.end()) == 3 && owned::live == 4);
    values.sort(linked_unit::key_less{});
    expect(values.front().key == 2);
#endif
    moved.clear(); values.clear();
    expect(owned::live == 0);
}
template<class Sequence> void merge_failure() {
#if defined(__cpp_exceptions)
    Sequence left; left.emplace_front(3, 3); left.emplace_front(1, 1);
    Sequence right; right.emplace_front(4, 4); right.emplace_front(2, 2);
    int comparisons = 2;
    bool caught = false;
    try { left.merge(right, linked_unit::throwing_less{&comparisons}); } catch (int code) { caught = code == 33; }
    expect(caught && std::distance(left.begin(), left.end()) == 3 && std::distance(right.begin(), right.end()) == 1);
    expect(owned::live == 4);
    left.merge(right, linked_unit::key_less{});
    expect(right.empty() && std::distance(left.begin(), left.end()) == 4);
#endif
}
int main() {
    {
        std::stack<linked_unit::immovable, std::list<linked_unit::immovable>> stack;
        stack.emplace(1, 1);
        std::queue<linked_unit::immovable, std::list<linked_unit::immovable>> queue;
        queue.emplace(2, 2); queue.emplace(3, 3);
        expect(stack.top().id == 1 && queue.front().id == 2 && linked_unit::immovable::live == 3);
        queue.pop(); stack.pop();
        expect(queue.front().id == 3 && linked_unit::immovable::live == 1);
    }
    expect(linked_unit::immovable::live == 0);
    lifetime_and_failure<std::list<owned>>();
    lifetime_and_failure<std::forward_list<owned>>();
    merge_failure<std::list<owned>>(); expect(owned::live == 0);
    merge_failure<std::forward_list<owned>>(); expect(owned::live == 0);
    std::list<linked_unit::aligned_value> aligned;
    aligned.emplace_back(1);
    expect(reinterpret_cast<std::uintptr_t>(std::addressof(aligned.front())) % 64 == 0);
    std::forward_list<linked_unit::aligned_value> forward;
    forward.emplace_front(2);
    expect(reinterpret_cast<std::uintptr_t>(std::addressof(forward.front())) % 64 == 0);
    return runtime_unit::finish();
}
