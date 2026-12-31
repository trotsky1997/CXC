// SPDX-License-Identifier: Apache-2.0
#include <iterator>
#include <type_traits>

using difference = std::iterator_traits<int*>::difference_type;

// A single-pass cursor returns a value on post-increment. Verify both
// forwarding and restoring the remaining length when the cursor throws.
struct Input {
    using iterator_category = std::input_iterator_tag;
    using difference_type = difference;
    using value_type = int;
    using pointer = void;
    using reference = int;
    int value;
    int* reads;
    bool fail;
    int operator*() const { ++*reads; return value; }
    Input& operator++() {
        if (fail) {
            fail = false;
            throw 7;
        }
        ++value;
        return *this;
    }
    int operator++(int) { int old = value; ++*this; return old; }
};

struct BothWays {
    using iterator_category = std::bidirectional_iterator_tag;
    using difference_type = difference;
    using value_type = int;
    using pointer = int*;
    using reference = int&;
    int* position;
    int& operator*() const { return *position; }
    BothWays& operator++() { ++position; return *this; }
    BothWays& operator--() { --position; return *this; }
    BothWays operator++(int) { auto old = *this; ++*this; return old; }
    BothWays operator--(int) { auto old = *this; --*this; return old; }
    bool operator==(const BothWays& it) const { return position == it.position; }
};

int main(int argc, char** argv) {
    int values[] = {11, 22, 33, 44};
    auto first = std::counted_iterator(values, 3);
    static_assert(std::is_same_v<decltype(first), std::counted_iterator<int*>>);
    if (argc > 1) {
        switch (argv[1][0]) {
        case 'n': return std::counted_iterator(values, -1).count();
        case 'e': first += 3; ++first; break;
        case 'r': return first[3]; // in the array but outside the counted range
        case 'o': first -= (-__PTRDIFF_MAX__ - 1); break;
        }
        return 1;
    }
    const auto end = std::default_sentinel;
    const int* ptr = values;
    const auto read = std::counted_iterator(ptr, 3);
    static_assert(std::is_same_v<decltype(*read), const int&>);
    if (*read != 11 || read.base() != ptr || read[2] != 33) return 2;
    if (read == end || end == read || end - read != 3 || read - end != -3) return 3;
    auto second = first + 1;
    if (second - first != 1 || first - second != -1 || !(first < second)) return 4;
    if (second.base() != values + 1 || !(second > first) || first.count() != 3) return 5;
    auto last = 2 + second;
    if (last != end || end != last || last - first != 3 || last.base() != values + 3) return 6;
    if (*--last != 33 || last.count() != 1 || *last++ != 33 || last != end) return 7;
    last -= 3;
    *last = 17;
    if (last != first || values[0] != 17 || *(last++).base() != 17 || *last != 22) return 8;
    auto empty = std::counted_iterator(static_cast<int*>(nullptr), 0);
    empty += 0;
    if (!(end == empty) || empty.base() || empty - end) return 9;
    auto back = std::counted_iterator(BothWays{values + 3}, 0);
    --back;
    if (*back != 33 || back.count() != 1 || *back++ != 33 || back != end) return 10;
    int reads = 0;
    auto single = std::counted_iterator(Input{5, &reads, true}, 2);
    try { (void)single++; return 11; }
    catch (int code) { if (code != 7 || single.count() != 2) return 12; }
    if (single == end || reads || single++ != 5 || reads) return 13;
    if (single.count() != 1 || *single != 6 || reads != 1) return 14;
    ++single;
    if (single != end || reads != 1) return 15;
    return 42;
}
