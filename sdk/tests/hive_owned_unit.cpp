// SPDX-License-Identifier: Apache-2.0
#include <hive>
#include <cassert>
#include <iterator>
#include <utility>

struct tracked {
    static inline int alive = 0;
    static inline bool fail = false;
    int value;
    explicit tracked(int v) : value(v) {
#if defined(__cpp_exceptions)
        if (fail) throw 7;
#endif
        ++alive;
    }
    tracked(const tracked& other) : value(other.value) { ++alive; }
    tracked(tracked&& other) noexcept : value(other.value) { ++alive; }
    ~tracked() noexcept { --alive; }
};
struct immovable {
    int value;
    explicit immovable(int v) : value(v) {}
    immovable(const immovable&) = delete;
    immovable(immovable&&) = delete;
};

static_assert(std::bidirectional_iterator<std::hive<int>::iterator>);
static_assert(std::bidirectional_iterator<std::hive<int>::const_iterator>);

int main() {
    {
        std::hive<tracked> values;
        values.reserve(20);
        assert(values.capacity() >= 20);
        auto first = values.emplace(1);
        auto survivor = values.emplace(2);
        const auto* address = &*survivor;
        assert(values.erase(first) == survivor);
        auto replacement = values.emplace(4);
        assert(replacement->value == 4 && survivor->value == 2 && &*survivor == address);
        for (int n = 0; n != 40; ++n) values.emplace(n + 10);
        assert(survivor == values.begin() && &*survivor == address);
        assert((--values.end())->value == 49);
        assert(values.rbegin()->value == 49);
        auto moved_iterator = survivor;
        std::hive<tracked> moved(std::move(values));
        assert(values.empty() && moved_iterator == moved.begin() && &*moved_iterator == address);
        assert(moved.erase(moved_iterator) == replacement);
        assert(replacement->value == 4);
#if defined(__cpp_exceptions)
        const auto before = moved.size();
        tracked::fail = true;
        bool caught = false;
        try { moved.emplace(99); } catch (int n) { caught = n == 7; }
        tracked::fail = false;
        assert(caught && moved.size() == before && replacement->value == 4);
#endif
        std::hive<tracked> copied(moved);
        assert(copied.size() == moved.size() && &*copied.begin() != &*moved.begin());
        std::hive<tracked> other;
        auto other_iterator = other.emplace(8);
        moved.swap(other);
        assert(other_iterator == moved.begin() && replacement == other.begin());
        auto stop = other.begin();
        ++stop; ++stop;
        auto returned = other.erase(other.begin(), stop);
        assert(returned == stop && returned->value == 11);
        other.clear();
        assert(other.empty() && other.begin() == other.end() && other.capacity() >= 20);
    }
    assert(tracked::alive == 0);
    {
        std::hive<immovable> values;
        auto first = values.emplace(1);
        auto second = values.emplace(2);
        values.erase(first);
        values.emplace(3);
        assert(second == values.begin() && second->value == 2);
    }
    {
        const int source[]{3,1,4};
        std::hive<int> range(source, source + 3);
        const auto& const_range = range;
        auto last = const_range.end();
        assert(*--last == 4 && range.size() == 3);
        range = {8,9};
        assert(*range.begin() == 8 && *range.rbegin() == 9);
        std::hive<int> empty;
        range.swap(empty);
        assert(range.empty() && empty.size() == 2);
    }
}
