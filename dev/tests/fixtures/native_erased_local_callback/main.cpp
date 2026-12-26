// SPDX-License-Identifier: Apache-2.0
#include <cx/erased_local_callback.hpp>

struct Record { int score; int visits; };
struct Counts { int moves; int destroys; int releases; int calls; };

template<int Direction> struct Local {
    Counts* counts;
    int offset;
    bool owns;
    Local(Counts* c,int n) noexcept : counts(c), offset(n), owns(true) {}
    Local(const Local&) = delete;
    Local& operator=(const Local&) = delete;
    Local(Local&& other) noexcept
        : counts(other.counts), offset(other.offset), owns(other.owns) {
        ++counts->moves;
        other.owns = false;
    }
    ~Local() noexcept {
        ++counts->destroys;
        if (owns) ++counts->releases;
    }
    bool operator()(int depth,int event,Record& record) noexcept {
        ++counts->calls;
        ++record.visits;
        record.score += Direction*(depth + event + offset);
        return Direction > 0;
    }
};

struct alignas(16) Boundary {
    unsigned char bytes[64];
    Boundary() noexcept : bytes{} { bytes[63] = 42; }
    Boundary(Boundary&&) noexcept = default;
    ~Boundary() noexcept = default;
    bool operator()(int depth,int event,Record& record) noexcept {
        if (depth != 63 || event != 1) return false;
        record.score = bytes[63];
        return true;
    }
};

using Callback = cx::rt::erased_local_callback<Record>;
using cx::rt::move;
static_assert(sizeof(Local<1>) <= 64 && sizeof(Local<-1>) <= 64);
static_assert(sizeof(Boundary) == 64 && alignof(Boundary) == 16);

int main() {
    Counts plus{0,0,0,0};
    Counts minus{0,0,0,0};
    Record record{0,0};
    bool result = true;
    {
        Local<1> positive(&plus,10);
        Local<-1> negative(&minus,3);
        Callback first;
        if (first.occupied() || first.try_invoke(result,1,1,record) ||
            !result || record.visits != 0) return 1;
        first.reset();
        if (!first.emplace(move(positive)) || !first.occupied() ||
            positive.owns || plus.moves != 1 || plus.destroys != 0) return 2;
        // An occupied owner never moves the refused target.
        if (first.emplace(move(negative)) || !negative.owns ||
            minus.moves != 0 || minus.calls != 0) return 3;
        if (!first.try_invoke(result,1,2,record) || !result ||
            record.score != 13 || record.visits != 1 || plus.calls != 1) return 4;

        Callback second(move(first));
        if (first.occupied() || !second.occupied() || plus.moves != 2 ||
            plus.destroys != 1 || plus.releases != 0) return 5;
        if (first.try_invoke(result,9,9,record) || !result ||
            record.score != 13 || record.visits != 1 || plus.calls != 1) return 6;
        // Same erased owner type, different real target; the original
        // positive remains live in second with a different actual thunk.
        if (!first.emplace(move(negative)) || negative.owns || minus.moves != 1) return 7;
        if (!first.try_invoke(result,2,1,record) || result ||
            record.score != 7 || record.visits != 2 || minus.calls != 1) return 8;
        if (!second.try_invoke(result,1,1,record) || !result ||
            record.score != 19 || record.visits != 3 || plus.calls != 2) return 9;

        second.reset();
        second.reset();
        if (second.occupied() || plus.destroys != 2 || plus.releases != 1) return 10;
        Callback empty(move(second));
        if (empty.occupied() || second.occupied() || plus.moves != 2) return 11;
        // first still owns the negative target: scope exit destroys it.
    }
    if (plus.moves != 2 || plus.destroys != 3 || plus.releases != 1 || plus.calls != 2 ||
        minus.moves != 1 || minus.destroys != 2 || minus.releases != 1 || minus.calls != 1) return 12;

    Boundary max;
    Callback boundary;
    result = false;
    if (!boundary.emplace(move(max)) || !boundary.try_invoke(result,63,1,record) ||
        !result || record.score != 42) return 13;
    boundary.reset();
    if (boundary.occupied()) return 14;
    return 42;
}
