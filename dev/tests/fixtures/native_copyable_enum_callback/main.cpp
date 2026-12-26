// SPDX-License-Identifier: Apache-2.0
#include <cx/copyable_enum_callback.hpp>

enum class Event : std::uint8_t { start,key,value };
struct Record { int score; int visits; };
struct Counts { int copies; int moves; int destroys; int releases; int calls; };

struct Predicate {
    Counts* counts;
    int offset;
    mutable int seen;
    bool owns;
    Predicate(Counts* c,int n) noexcept : counts(c), offset(n), seen(0), owns(true) {}
    Predicate(const Predicate& other) noexcept
        : counts(other.counts), offset(other.offset), seen(other.seen), owns(true) {
        ++counts->copies;
    }
    Predicate(Predicate&& other) noexcept
        : counts(other.counts), offset(other.offset), seen(other.seen), owns(other.owns) {
        ++counts->moves;
        other.owns = false;
    }
    ~Predicate() noexcept {
        ++counts->destroys;
        if (owns) ++counts->releases;
    }
    bool operator()(int depth,Event event,Record& record) const noexcept {
        ++counts->calls;
        ++seen;
        ++record.visits;
        record.score += offset + depth + seen + (event == Event::key ? 1 : 0);
        return event != Event::value;
    }
};

using Callback = cx::rt::copyable_enum_callback<Event,Record>;
using cx::rt::move;
static_assert(cx::rt::is_same<__underlying_type(Event),std::uint8_t>::value);
static_assert(sizeof(Predicate) <= 64 && alignof(Predicate) <= 16);

int main() {
    Counts counters{0,0,0,0,0};
    Record record{0,0};
    bool decision = true;
    {
        Predicate supplied(&counters,10);
        Callback first(nullptr);
        if (first || first.try_invoke(decision,1,Event::start,record) ||
            !decision || record.visits != 0) return 1;
        Callback null_copy(first);
        if (null_copy || counters.copies != 0) return 2;
        if (!first.emplace(move(supplied)) || !first || supplied.owns ||
            counters.moves != 1) return 3;

        const Callback& observed = first;
        if (!observed.try_invoke(decision,1,Event::key,record) || !decision ||
            record.score != 13 || record.visits != 1 || counters.calls != 1) return 4;

        // The actual vendor passes a const callback by value. This
        // construction owns a distinct copy of the current target state.
        const Callback cloned(observed);
        if (!cloned || !first || counters.copies != 1 || counters.moves != 1) return 5;
        if (first.try_copy_from(cloned) || first.try_copy_from(first) ||
            counters.copies != 1) return 6;
        if (!cloned.try_invoke(decision,1,Event::key,record) || !decision ||
            record.score != 27 || record.visits != 2 || counters.calls != 2) return 7;
        // Independence: first still had seen=1 before this call.
        if (!observed.try_invoke(decision,1,Event::key,record) || !decision ||
            record.score != 41 || record.visits != 3 || counters.calls != 3) return 8;

        Callback vacancy;
        if (vacancy.try_copy_from(null_copy) || vacancy || counters.copies != 1) return 9;
        if (!vacancy.try_copy_from(observed) || !vacancy ||
            counters.copies != 2) return 10;
        Callback moved(move(vacancy));
        if (vacancy || !moved || counters.moves != 2 ||
            counters.destroys != 1 || counters.releases != 0) return 11;
        if (vacancy.try_invoke(decision,9,Event::value,record) || !decision ||
            record.score != 41 || record.visits != 3 || counters.calls != 3) return 12;
        const Callback& const_moved = moved;
        if (!const_moved.try_invoke(decision,2,Event::value,record) || decision ||
            record.score != 56 || record.visits != 4 || counters.calls != 4) return 13;

        moved.reset();
        moved.reset();
        if (moved || counters.destroys != 2 || counters.releases != 1 ||
            observed.try_invoke(decision,0,Event::start,record) == false ||
            !decision || record.score != 69 || counters.calls != 5) return 14;
        // first and cloned own distinct remaining targets and release at exit.
    }
    if (counters.copies != 2 || counters.moves != 2 || counters.destroys != 5 ||
        counters.releases != 3 || counters.calls != 5 || record.visits != 5) return 15;
    return 42;
}
