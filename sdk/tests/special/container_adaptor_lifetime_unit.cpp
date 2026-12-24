// SPDX-License-Identifier: Apache-2.0
#include <stack>
#include <queue>
#include <memory>
#include <type_traits>
#include "container_adaptor_test_support.hpp"
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
using adaptor_unit::owned;
static_assert(!std::is_copy_constructible_v<std::stack<std::unique_ptr<int>>>);
static_assert(!std::is_copy_constructible_v<std::queue<std::unique_ptr<int>>>);
static_assert(!std::is_copy_constructible_v<std::priority_queue<std::unique_ptr<int>>>);
int main() {
    {
        std::stack<adaptor_unit::immovable> stack;
        auto& item = stack.emplace(3);
        expect(item.value == 3 && adaptor_unit::immovable::live == 1);
        std::queue<adaptor_unit::immovable> queue;
        queue.emplace(4); queue.emplace(5);
        expect(queue.front().value == 4 && queue.back().value == 5 && adaptor_unit::immovable::live == 3);
        stack.pop(); queue.pop();
        expect(adaptor_unit::immovable::live == 1 && queue.front().value == 5);
    }
    expect(adaptor_unit::immovable::live == 0);
    {
        std::stack<owned> original;
        original.emplace(1); original.emplace(2);
        auto copy = original;
        expect(owned::live == 4 && copy.top().value == 2);
        auto moved = std::move(copy);
        expect(copy.empty() && owned::live == 4);
        original.pop();
        expect(owned::live == 3);
        original = std::move(moved);
        expect(moved.empty() && original.size() == 2 && owned::live == 2);
    }
    expect(owned::live == 0);
    {
        std::queue<owned> source;
        source.emplace(7); source.emplace(8);
        auto copy = source;
        copy.pop();
        expect(owned::live == 3 && copy.front().value == 8);
        source.swap(copy);
        expect(source.front().value == 8 && copy.front().value == 7);
    }
    expect(owned::live == 0);
    {
        std::priority_queue<owned> heap;
        heap.emplace(5); heap.emplace(1); heap.emplace(9);
        expect(owned::live == 3 && heap.top().value == 9);
        auto copy = heap;
        expect(owned::live == 6);
        auto moved = std::move(copy);
        expect(copy.empty() && moved.top().value == 9 && owned::live == 6);
        moved.pop();
        expect(owned::live == 5 && moved.top().value == 5);
    }
    expect(owned::live == 0);
    return runtime_unit::finish();
}
