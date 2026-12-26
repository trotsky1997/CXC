// SPDX-License-Identifier: Apache-2.0
#include <cx/owned_callable_core.hpp>

struct Record {
    int score;
    int visits;
};

// A real move-only caller-supplied object, with a single owned logical
// lifetime token and explicit independent counters.
struct ParserCallback {
    int* moves;
    int* releases;
    int* calls;
    int offset;
    bool owns;
    ParserCallback(int* m,int* r,int* c,int n) noexcept
        : moves(m), releases(r), calls(c), offset(n), owns(true) {}
    ParserCallback(const ParserCallback&) = delete;
    ParserCallback& operator=(const ParserCallback&) = delete;
    ParserCallback(ParserCallback&& other) noexcept
        : moves(other.moves), releases(other.releases), calls(other.calls),
          offset(other.offset), owns(other.owns) {
        ++*moves;
        other.owns = false;
    }
    ~ParserCallback() { if (owns) ++*releases; }
    bool operator()(int depth,int event,Record& record) noexcept {
        ++*calls;
        ++record.visits;
        record.score += depth + event + offset;
        return depth < 4;
    }
};

struct ExactPayload {
    unsigned char bytes[64];
    bool operator()(unsigned index) const noexcept {
        return index < 64u && bytes[index] == 42;
    }
};

using cx::rt::owned_callable;
using cx::rt::move;
static_assert(sizeof(ExactPayload) == 64);
static_assert(sizeof(ParserCallback) <= 64);
static_assert(owned_callable<ExactPayload>::maximum_callable_bytes() == 64);
static_assert(owned_callable<ExactPayload>::maximum_callable_alignment() == 16);

int main() {
    int moves = 0;
    int releases = 0;
    int calls = 0;
    Record record{0,0};
    bool decision = false;
    {
        ParserCallback supplied(&moves,&releases,&calls,10);
        owned_callable<ParserCallback> first(move(supplied));
        if (!first.active() || supplied.owns || moves != 1 || releases != 0) return 1;

        if (!first.try_invoke(decision,1,2,record) || !decision ||
            record.score != 13 || record.visits != 1 || calls != 1) return 2;

        owned_callable<ParserCallback> second(move(first));
        if (first.active() || !second.active() || moves != 2 || releases != 0) return 3;

        // A moved-from owner is not callable and preserves the caller's
        // output and record. This is not the callback's false result.
        decision = true;
        if (first.try_invoke(decision,9,9,record) || !decision ||
            record.score != 13 || record.visits != 1 || calls != 1) return 4;

        if (!second.try_invoke(decision,5,1,record) || decision ||
            record.score != 29 || record.visits != 2 || calls != 2) return 5;
    }
    if (moves != 2 || releases != 1 || calls != 2) return 6;

    ExactPayload full{};
    full.bytes[63] = 42;
    owned_callable<ExactPayload> boundary(move(full));
    if (!boundary.active() || !boundary.try_invoke(decision,63u) || !decision ||
        !boundary.try_invoke(decision,64u) || decision) return 7;
    return 42;
}
