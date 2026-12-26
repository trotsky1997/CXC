// SPDX-License-Identifier: Apache-2.0
#include <cx/algorithm_primitives.hpp>

struct EqualValue {
    int* calls;
    int value;
    bool operator()(int x) const noexcept {
        ++*calls;
        return x == value;
    }
};

struct LessValue {
    int* calls;
    int value;
    bool operator()(int x) const noexcept {
        ++*calls;
        return x < value;
    }
};

struct ScaleValue {
    int* calls;
    int multiplier;
    int operator()(int x) const noexcept {
        ++*calls;
        return x * multiplier;
    }
};

struct CountedOutput {
    int* position;
    int* increments;
    int& operator*() const noexcept { return *position; }
    CountedOutput& operator++() noexcept {
        ++position;
        ++*increments;
        return *this;
    }
};

struct Record {
    int key;
    int value;
};

struct ForwardCursor {
    const Record* position;
    int* increments;
    const Record& operator*() const noexcept { return *position; }
    ForwardCursor& operator++() noexcept {
        ++position;
        ++*increments;
        return *this;
    }
    bool operator!=(const ForwardCursor& other) const noexcept {
        return position != other.position;
    }
};

struct RecordBefore {
    int* calls;
    bool operator()(const Record& record, int value) const noexcept {
        ++*calls;
        return record.key < value;
    }
};

struct CountedBidirectional {
    int* position;
    int* increments;
    int* decrements;
    int* dereferences;
    int& operator*() const noexcept {
        ++*dereferences;
        return *position;
    }
    CountedBidirectional& operator++() noexcept {
        ++position; ++*increments; return *this;
    }
    CountedBidirectional& operator--() noexcept {
        --position; ++*decrements; return *this;
    }
    bool operator!=(const CountedBidirectional& other) const noexcept {
        return position != other.position;
    }
};

struct MoveTracked {
    int value;
    int* moves;
    MoveTracked(int n, int* count) noexcept : value(n), moves(count) {}
    MoveTracked(const MoveTracked&) = delete;
    MoveTracked& operator=(const MoveTracked&) = delete;
    MoveTracked(MoveTracked&& other) noexcept : value(other.value), moves(other.moves) {
        ++*moves;
        other.value = -1;
    }
    MoveTracked& operator=(MoveTracked&& other) noexcept {
        value = other.value;
        moves = other.moves;
        ++*moves;
        other.value = -1;
        return *this;
    }
};

struct RecordOrder {
    int* calls;
    bool operator()(const Record& record, int value) const noexcept {
        ++*calls;
        return record.key < value;
    }
    bool operator()(int value, const Record& record) const noexcept {
        ++*calls;
        return value < record.key;
    }
};

struct RemoveTracked {
    int value;
    int* moves;
    int* comparisons;
    RemoveTracked(int n, int* m, int* c) noexcept
        : value(n), moves(m), comparisons(c) {}
    RemoveTracked(const RemoveTracked&) = delete;
    RemoveTracked& operator=(const RemoveTracked&) = delete;
    RemoveTracked(RemoveTracked&& other) noexcept
        : value(other.value), moves(other.moves), comparisons(other.comparisons) {
        ++*moves; other.value = -1;
    }
    RemoveTracked& operator=(RemoveTracked&& other) noexcept {
        value = other.value; moves = other.moves; comparisons = other.comparisons;
        ++*moves; other.value = -1; return *this;
    }
    bool operator==(int key) const noexcept {
        ++*comparisons;
        return value == key;
    }
};

// Independent caller checks both generic instantiation and exact
// short-circuit work. The only output is an observed success exit.
int main() {
    int values[6] = {4, 7, 7, 10, 12, 19};
    const int* first = values;
    const int* last = values + 6;
    unsigned other[4] = {3u, 41u, 42u, 9u};
    if (cx::rt::algorithm::find(first,last,7) != first + 1) return 1;
    if (cx::rt::algorithm::find(first,last,99) != last) return 2;
    if (cx::rt::algorithm::find(first,first,4) != first) return 3;
    if (cx::rt::algorithm::find(other,other + 4,42u) != other + 2) return 4;

    int calls = 0;
    EqualValue eq{&calls,7};
    if (cx::rt::algorithm::find_if(first,last,eq) != first + 1 || calls != 2) return 5;
    calls = 0; eq.value = 99;
    if (cx::rt::algorithm::find_if(first,last,eq) != last || calls != 6) return 6;
    calls = 0;
    if (cx::rt::algorithm::find_if(first,first,eq) != first || calls != 0) return 7;

    LessValue less{&calls,20};
    if (!cx::rt::algorithm::all_of(first,last,less) || calls != 6) return 8;
    calls = 0; less.value = 10;
    if (cx::rt::algorithm::all_of(first,last,less) || calls != 4) return 9;
    calls = 0;
    if (!cx::rt::algorithm::all_of(first,first,less) || calls != 0) return 10;

    eq.value = 7;
    if (cx::rt::algorithm::none_of(first,last,eq) || calls != 2) return 11;
    calls = 0; eq.value = 99;
    if (!cx::rt::algorithm::none_of(first,last,eq) || calls != 6) return 12;
    calls = 0;
    if (!cx::rt::algorithm::none_of(first,first,eq) || calls != 0) return 13;
    unsigned copied[8] = {99u,99u,99u,99u,99u,99u,99u,99u};
    if (cx::rt::algorithm::copy(first,last,copied + 1) != copied + 7 ||
        copied[0] != 99u || copied[1] != 4u || copied[2] != 7u ||
        copied[3] != 7u || copied[4] != 10u || copied[5] != 12u ||
        copied[6] != 19u || copied[7] != 99u) return 14;
    if (cx::rt::algorithm::copy(first,first,copied) != copied ||
        copied[0] != 99u) return 15;

    cx::rt::algorithm::fill(copied + 2,copied + 5,42u);
    if (copied[0] != 99u || copied[1] != 4u || copied[2] != 42u ||
        copied[3] != 42u || copied[4] != 42u || copied[5] != 12u ||
        copied[6] != 19u || copied[7] != 99u) return 16;
    cx::rt::algorithm::fill(copied + 5,copied + 5,3u);
    if (copied[5] != 12u) return 17;

    int mapped[8] = {-1,-1,-1,-1,-1,-1,-1,-1};
    int increments = 0;
    CountedOutput cursor{mapped + 1,&increments};
    ScaleValue scale{&calls,2};
    CountedOutput finish = cx::rt::algorithm::transform(first,last,cursor,scale);
    if (finish.position != mapped + 7 || calls != 6 || increments != 6 ||
        mapped[0] != -1 || mapped[1] != 8 || mapped[2] != 14 ||
        mapped[3] != 14 || mapped[4] != 20 || mapped[5] != 24 ||
        mapped[6] != 38 || mapped[7] != -1) return 18;

    calls = 0; increments = 0;
    finish = cx::rt::algorithm::transform(first,first,cursor,scale);
    if (finish.position != mapped + 1 || calls != 0 || increments != 0 ||
        mapped[1] != 8) return 19;

    // Exact in-place unary transform is legal. The operation observes each
    // element once before the result is written back to that element.
    if (cx::rt::algorithm::transform(values,values + 6,values,scale) != values + 6 ||
        calls != 6 || values[0] != 8 || values[1] != 14 ||
        values[2] != 14 || values[3] != 20 || values[4] != 24 ||
        values[5] != 38) return 20;
    Record records[6] = {{1,11},{3,33},{3,34},{7,77},{10,100},{19,190}};
    const Record* ptr = records;
    if (cx::rt::algorithm::forward_distance(ptr,ptr + 6) != 6 ||
        cx::rt::algorithm::forward_distance(ptr,ptr) != 0) return 21;
    cx::rt::algorithm::advance_forward(ptr,2);
    cx::rt::algorithm::advance_forward(ptr,0);
    if (ptr != records + 2 || ptr->value != 34) return 22;

    int traversal = 0;
    ForwardCursor front{records,&traversal};
    ForwardCursor rear{records + 6,&traversal};
    if (cx::rt::algorithm::forward_distance(front,rear) != 6 || traversal != 6 ||
        cx::rt::algorithm::forward_distance(front,front) != 0 || traversal != 6) return 23;
    traversal = 0;
    ForwardCursor step = front;
    cx::rt::algorithm::advance_forward(step,2);
    cx::rt::algorithm::advance_forward(step,0);
    if (step.position != records + 2 || traversal != 2) return 24;

    int comparisons = 0;
    RecordBefore before{&comparisons};
    if (cx::rt::algorithm::lower_bound(records,records + 6,3,before) != records + 1 ||
        comparisons != 3) return 25;
    traversal = 0; comparisons = 0;
    ForwardCursor found = cx::rt::algorithm::lower_bound(front,rear,8,before);
    if (found.position != records + 4 || comparisons != 3 || traversal != 11) return 26;
    traversal = 0; comparisons = 0;
    found = cx::rt::algorithm::lower_bound(front,rear,99,before);
    if (found.position != records + 6 || comparisons != 2 || traversal != 12) return 27;
    traversal = 0; comparisons = 0;
    found = cx::rt::algorithm::lower_bound(front,front,99,before);
    if (found.position != records || comparisons != 0 || traversal != 0) return 28;

    int moves = 0;
    MoveTracked left(42,&moves);
    MoveTracked right(7,&moves);
    cx::rt::algorithm::swap_elements(left,right);
    if (left.value != 7 || right.value != 42 || moves != 3) return 29;

    int odd[7] = {99,1,2,3,4,5,99};
    int reverse_increments = 0;
    int reverse_decrements = 0;
    int dereferences = 0;
    CountedBidirectional begin{odd + 1,&reverse_increments,&reverse_decrements,&dereferences};
    CountedBidirectional end{odd + 6,&reverse_increments,&reverse_decrements,&dereferences};
    cx::rt::algorithm::reverse(begin,end);
    if (odd[0] != 99 || odd[1] != 5 || odd[2] != 4 || odd[3] != 3 ||
        odd[4] != 2 || odd[5] != 1 || odd[6] != 99 ||
        reverse_increments != 2 || reverse_decrements != 3 || dereferences != 4) return 30;
    reverse_increments = 0; reverse_decrements = 0; dereferences = 0;
    cx::rt::algorithm::reverse(begin,begin);
    if (reverse_increments != 0 || reverse_decrements != 0 || dereferences != 0) return 31;
    CountedBidirectional singleton{odd + 2,&reverse_increments,&reverse_decrements,&dereferences};
    cx::rt::algorithm::reverse(begin,singleton);
    if (odd[1] != 5 || reverse_increments != 0 || reverse_decrements != 1 ||
        dereferences != 0) return 32;

    unsigned even[4] = {1u,2u,3u,4u};
    cx::rt::algorithm::reverse(even,even + 4);
    if (even[0] != 4u || even[1] != 3u || even[2] != 2u || even[3] != 1u) return 33;
    int sorted[6] = {1,3,3,7,10,19};
    if (!cx::rt::algorithm::binary_search(sorted,sorted + 6,3) ||
        cx::rt::algorithm::binary_search(sorted,sorted + 6,8) ||
        cx::rt::algorithm::binary_search(sorted,sorted,3) ||
        cx::rt::algorithm::binary_search(sorted,sorted + 6,99)) return 34;

    traversal = 0; comparisons = 0;
    RecordOrder order{&comparisons};
    if (!cx::rt::algorithm::binary_search(front,rear,3,order) ||
        comparisons != 4 || traversal != 11) return 35;
    traversal = 0; comparisons = 0;
    if (cx::rt::algorithm::binary_search(front,rear,8,order) ||
        comparisons != 4 || traversal != 11) return 36;
    traversal = 0; comparisons = 0;
    if (cx::rt::algorithm::binary_search(front,front,8,order) ||
        comparisons != 0 || traversal != 0) return 37;

    int remove_values[8] = {99,1,7,2,7,3,7,99};
    if (cx::rt::algorithm::remove(remove_values + 1,remove_values + 7,7) != remove_values + 4 ||
        remove_values[0] != 99 || remove_values[1] != 1 || remove_values[2] != 2 ||
        remove_values[3] != 3 || remove_values[7] != 99) return 38;
    int no_remove[3] = {1,2,3};
    if (cx::rt::algorithm::remove(no_remove,no_remove + 3,8) != no_remove + 3 ||
        no_remove[0] != 1 || no_remove[1] != 2 || no_remove[2] != 3) return 39;
    int all_remove[3] = {7,7,7};
    if (cx::rt::algorithm::remove(all_remove,all_remove + 3,7) != all_remove) return 40;
    if (cx::rt::algorithm::remove(no_remove,no_remove,1) != no_remove ||
        no_remove[0] != 1) return 41;

    int remove_moves = 0;
    int remove_comparisons = 0;
    RemoveTracked retained[6] = {{1,&remove_moves,&remove_comparisons},
        {7,&remove_moves,&remove_comparisons},{2,&remove_moves,&remove_comparisons},
        {7,&remove_moves,&remove_comparisons},{3,&remove_moves,&remove_comparisons},
        {7,&remove_moves,&remove_comparisons}};
    if (cx::rt::algorithm::remove(retained,retained + 6,7) != retained + 3 ||
        retained[0].value != 1 || retained[1].value != 2 || retained[2].value != 3 ||
        remove_moves != 2 || remove_comparisons != 6) return 43;
    return 42;
}
