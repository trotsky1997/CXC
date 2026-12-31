// SPDX-License-Identifier: Apache-2.0
#include <algorithm>

struct Record {
    int key;
    int ordinal;
    static inline int live = 0;

    Record(int k, int o) : key(k), ordinal(o) { ++live; }
    Record(const Record&) = delete;
    Record& operator=(const Record&) = delete;

    Record(Record&& other) noexcept : key(other.key), ordinal(other.ordinal) {
        other.ordinal = -1;
        ++live;
    }

    Record& operator=(Record&& other) noexcept {
        if (this == &other) {
            ++self_moves;
            return *this;
        }
        key = other.key;
        ordinal = other.ordinal;
        other.ordinal = -1;
        return *this;
    }

    bool operator<(const Record& other) const { return key < other.key; }
    bool operator==(const Record& other) const { return key == other.key; }
    ~Record() { --live; }
    static inline int self_moves = 0;
};

static bool reversed(const Record& a, const Record& b) {
    return a.key > b.key;
}

int main() {
    {
        Record items[] = {{3, 0}, {1, 1}, {2, 2}, {1, 3}, {4, 4}, {2, 5}};
        for (int n = 1; n <= 6; ++n)
            std::push_heap(items, items + n, reversed);

        for (int n = 6; n > 1; --n) {
            std::pop_heap(items, items + n, reversed);
            if (items[n - 1].ordinal < 0) return 1;
        }
        const int by_id[] = {3, 1, 2, 1, 4, 2};
        const int ascending[] = {1, 1, 2, 2, 3, 4};
        for (int i = 0; i < 6; ++i)
            if (items[i].key != ascending[5-i]) return 2;
        std::sort(items, items + 6);
        bool seen[6] = {};
        for (int i = 0; i < 6; ++i) {
            const int id = items[i].ordinal;
            if (id < 0 || id >= 6 || seen[id]) return 3;
            if (items[i].key != ascending[i] || items[i].key != by_id[id]) return 4;
            seen[id] = true;
        }
        const int first[] = {items[0].ordinal, items[2].ordinal, items[4].ordinal, items[5].ordinal};
        if (std::unique(items, items + 6) != items + 4) return 5;
        for (int i = 0; i < 4; ++i)
            if (items[i].ordinal != first[i] || items[i].key != i + 1) return 6;
        if (Record::self_moves != 0 || Record::live != 6) return 7;
    }
    if (Record::live != 0) return 8;
    return 42;
}
