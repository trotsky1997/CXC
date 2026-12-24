// SPDX-License-Identifier: Apache-2.0
#include <stack>
#include <queue>
#include "container_adaptor_test_support.hpp"
#include "runtime_ieee_test.hpp"
using runtime_unit::expect;
using adaptor_unit::owned;
int main() {
#if defined(__cpp_exceptions)
    {
        std::stack<owned, std::vector<owned>> source;
        source.emplace(1); source.emplace(2);
        owned::copies_before_throw = 1;
        bool caught = false;
        try { auto copy = source; static_cast<void>(copy); } catch (int code) { caught = code == 22; }
        owned::copies_before_throw = -1;
        expect(caught && source.size() == 2 && source.top().value == 2 && owned::live == 2);
        owned::constructions_before_throw = 0;
        caught = false;
        try { source.emplace(3); } catch (int code) { caught = code == 21; }
        owned::constructions_before_throw = -1;
        expect(caught && source.size() == 2 && owned::live == 2);
    }
    expect(owned::live == 0);
    {
        std::queue<owned> source;
        source.emplace(1); source.emplace(2);
        owned::copies_before_throw = 1;
        bool caught = false;
        try { auto copy = source; static_cast<void>(copy); } catch (int code) { caught = code == 22; }
        owned::copies_before_throw = -1;
        expect(caught && source.front().value == 1 && source.size() == 2 && owned::live == 2);
    }
    expect(owned::live == 0);
    {
        using Heap = std::priority_queue<owned, std::vector<owned>, adaptor_unit::throwing_less>;
        Heap heap;
        heap.emplace(1); heap.emplace(3);
        owned::constructions_before_throw = 0;
        bool caught = false;
        try { heap.emplace(9); } catch (int code) { caught = code == 21; }
        owned::constructions_before_throw = -1;
        expect(caught && heap.size() == 2 && heap.top().value == 3 && owned::live == 2);
        adaptor_unit::throwing_less::comparisons_before_throw = 0;
        caught = false;
        try { heap.emplace(2); } catch (int code) { caught = code == 23; }
        adaptor_unit::throwing_less::comparisons_before_throw = -1;
        expect(caught && heap.empty() && owned::live == 0);
        heap.emplace(1); heap.emplace(2); heap.emplace(3);
        adaptor_unit::throwing_less::comparisons_before_throw = 0;
        caught = false;
        try { heap.pop(); } catch (int code) { caught = code == 23; }
        adaptor_unit::throwing_less::comparisons_before_throw = -1;
        expect(caught && heap.empty() && owned::live == 0);
        heap.emplace(5); heap.emplace(7);
        adaptor_unit::throwing_less::reject_copy = true;
        caught = false;
        try { auto moved = std::move(heap); static_cast<void>(moved); } catch (int code) { caught = code == 24; }
        adaptor_unit::throwing_less::reject_copy = false;
        expect(caught && heap.empty() && owned::live == 0);
        heap.emplace(4);
        expect(heap.top().value == 4);
    }
#else
    {
        std::priority_queue<owned> heap;
        heap.emplace(1); heap.emplace(3);
        heap.pop(); heap.pop();
        expect(heap.empty());
    }
#endif
    expect(owned::live == 0);
    return runtime_unit::finish();
}
