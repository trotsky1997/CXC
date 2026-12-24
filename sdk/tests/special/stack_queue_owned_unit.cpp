// SPDX-License-Identifier: Apache-2.0
#include <stack>
#include <queue>
#include <array>
#include <inplace_vector>
#include <memory>
#include <type_traits>
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
int main() {
    static_assert(std::uses_allocator_v<std::stack<int>, std::allocator<int>>);
    static_assert(std::uses_allocator_v<std::queue<int>, std::allocator<int>>);
    std::stack<int> lifo;
    expect(lifo.empty() && lifo.size() == 0);
    lifo.push(1); lifo.emplace(2); lifo.push(3);
    const auto& const_lifo = lifo;
    expect(const_lifo.top() == 3 && lifo.size() == 3);
    lifo.top() = 4;
    lifo.pop(); expect(lifo.top() == 2);
    std::array added{5, 6, 7};
    lifo.push_range(added);
    expect(lifo.size() == 5 && lifo.top() == 7);
    auto copied = lifo;
    copied.pop();
    expect(copied.top() == 6 && lifo.top() == 7);
    std::stack<int> assigned;
    assigned = lifo;
    expect(assigned == lifo);
    std::stack<int> from_container(std::deque<int>{1, 2, 3});
    std::stack from_range(std::from_range, added);
    std::stack from_iterators(added.begin(), added.end());
    expect(from_range == from_iterators && from_container.top() == 3);
    lifo.swap(from_container);
    expect(lifo.top() == 3 && from_container.top() == 7);
    std::stack<int> allocator_stack(added.begin(), added.end(), std::allocator<int>{});
    expect(allocator_stack.top() == 7);
    std::stack<int, std::vector<int>> vector_stack;
    vector_stack.push(1); vector_stack.emplace(2);
    vector_stack.push(vector_stack.top());
    expect(vector_stack.size() == 3 && vector_stack.top() == 2);
    std::stack<int, std::inplace_vector<int, 4>> fixed;
    fixed.push_range(added);
    expect(fixed.top() == 7);

    std::queue<int> fifo;
    fifo.push(1); fifo.emplace(2); fifo.push(3);
    const auto& const_fifo = fifo;
    expect(const_fifo.front() == 1 && const_fifo.back() == 3 && fifo.size() == 3);
    fifo.front() = 4; fifo.back() = 30;
    fifo.pop();
    expect(fifo.front() == 2 && fifo.back() == 30);
    fifo.push_range(added);
    expect(fifo.size() == 5 && fifo.front() == 2 && fifo.back() == 7);
    std::queue<int> copied_fifo(fifo);
    expect(copied_fifo == fifo);
    copied_fifo.pop();
    expect(copied_fifo.front() == 30 && fifo.front() == 2);
    std::queue fifo_range(std::from_range, added);
    std::queue fifo_container(std::deque<int>{5, 6, 7});
    expect(fifo_range == fifo_container);
    std::queue<int> allocator_queue(std::allocator<int>{});
    allocator_queue.push_range(added);
    expect(allocator_queue.front() == 5 && allocator_queue.back() == 7);
    auto moved_fifo = std::move(fifo_range);
    expect(fifo_range.empty() && moved_fifo.front() == 5);
    fifo.swap(moved_fifo);
    expect(fifo.front() == 5 && moved_fifo.front() == 2);
    while (!fifo.empty()) fifo.pop();
    expect(fifo.size() == 0);
    std::stack<int> smaller(std::deque<int>{1}), bigger(std::deque<int>{2});
    expect(smaller < bigger);
    std::queue<int> earlier(std::deque<int>{1}), later(std::deque<int>{2});
    expect(earlier < later);
    return runtime_unit::finish();
}
