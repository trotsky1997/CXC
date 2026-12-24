// SPDX-License-Identifier: Apache-2.0
#include <queue>
#include <array>
#include <inplace_vector>
#include <memory>
#include <type_traits>
#include "container_adaptor_test_support.hpp"
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
struct observed_heap : std::priority_queue<int> {
    using std::priority_queue<int>::priority_queue;
    bool ordered() const { return std::is_heap(c.begin(), c.end(), comp); }
};
struct job { int priority, id; };
struct job_less { bool operator()(const job& a, const job& b) const noexcept { return a.priority < b.priority; } };
struct pointer_less {
    bool operator()(const std::unique_ptr<int>& a, const std::unique_ptr<int>& b) const noexcept { return *a < *b; }
};
int main() {
    static_assert(std::uses_allocator_v<std::priority_queue<int>, std::allocator<int>>);
    static_assert(std::is_same_v<decltype(std::declval<std::priority_queue<int>&>().top()), const int&>);
    int input[]{3, 1, 4, 4, 2, -1, 7, 7, 0};
    observed_heap heap(input, input + 9);
    constexpr int descending[]{7, 7, 4, 4, 3, 2, 1, 0, -1};
    expect(heap.ordered() && heap.size() == 9);
    for (auto expected : descending) {
        expect(heap.top() == expected && heap.ordered());
        heap.pop();
        expect(heap.ordered());
    }
    expect(heap.empty());
    heap.emplace(3); heap.push(8); heap.push(8); heap.emplace(1);
    expect(heap.top() == 8 && heap.size() == 4 && heap.ordered());
    std::array more{10, 2, 10};
    heap.push_range(more);
    expect(heap.top() == 10 && heap.size() == 7 && heap.ordered());
    auto copy = heap;
    copy.pop();
    expect(copy.top() == 10 && heap.size() == 7);
    std::priority_queue<int> allocated(std::allocator<int>{});
    allocated.push_range(more);
    expect(allocated.top() == 10);
    std::priority_queue<int> from_values(std::less<int>{}, std::vector<int>{2, 9, 1});
    expect(from_values.top() == 9);
    std::priority_queue<int> merged(more.begin(), more.end(), std::less<int>{}, std::vector<int>{30, 4});
    expect(merged.size() == 5 && merged.top() == 30);
    std::priority_queue ranged(std::from_range, more, std::greater<int>{});
    expect(ranged.top() == 2);
    std::priority_queue<int, std::vector<int>, adaptor_unit::direction> maximum;
    maximum.push(1); maximum.push(9);
    expect(maximum.top() == 9);
    std::priority_queue<int, std::vector<int>, adaptor_unit::direction> minimum(adaptor_unit::direction{true});
    minimum.push(2); minimum.push(8);
    maximum.swap(minimum);
    expect(maximum.top() == 2 && minimum.top() == 9);
    maximum.push(0); minimum.push(20);
    expect(maximum.top() == 0 && minimum.top() == 20);

    std::priority_queue<job, std::vector<job>, job_less> jobs;
    jobs.emplace(job{2, 0}); jobs.emplace(job{2, 1}); jobs.emplace(job{1, 2}); jobs.emplace(job{3, 3});
    int previous = 4;
    bool seen[4]{};
    while (!jobs.empty()) {
        const auto top = jobs.top();
        expect(top.priority <= previous && !seen[top.id]);
        seen[top.id] = true; previous = top.priority;
        jobs.pop();
    }
    expect(seen[0] && seen[1] && seen[2] && seen[3]);
    std::priority_queue<int, std::deque<int>> nodes;
    nodes.push_range(more);
    expect(nodes.top() == 10);
    std::priority_queue<int, std::inplace_vector<int, 4>> fixed;
    fixed.push(4); fixed.push(1); fixed.push(3);
    auto moved_fixed = std::move(fixed);
    expect(fixed.empty() && moved_fixed.top() == 4 && moved_fixed.size() == 3);
    std::priority_queue<std::unique_ptr<int>, std::vector<std::unique_ptr<int>>, pointer_less> owning;
    owning.push(std::make_unique<int>(2)); owning.emplace(std::make_unique<int>(5));
    expect(*owning.top() == 5);
    owning.pop();
    expect(*owning.top() == 2);
    return runtime_unit::finish();
}
