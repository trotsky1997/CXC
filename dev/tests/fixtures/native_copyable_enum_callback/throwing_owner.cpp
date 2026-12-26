// SPDX-License-Identifier: Apache-2.0
#include <cx/copyable_enum_callback.hpp>

enum class Event : std::uint8_t { object_start, key, value };
struct Record { int nodes; int limit; int unwound; };
struct ParseLimit { int code; int depth; };
struct Counts { int copies; int moves; int destroys; int releases; int calls; int live; };
struct Guard {
    Record* record;
    ~Guard() noexcept { ++record->unwound; }
};
struct Predicate {
    Counts* counts;
    bool owns;
    explicit Predicate(Counts* c) noexcept : counts(c), owns(true) { ++counts->live; }
    Predicate(const Predicate& other) noexcept : counts(other.counts), owns(true) {
        ++counts->copies; ++counts->live;
    }
    Predicate(Predicate&& other) noexcept : counts(other.counts), owns(other.owns) {
        ++counts->moves; other.owns=false;
    }
    ~Predicate() noexcept {
        ++counts->destroys;
        if (owns) { ++counts->releases; --counts->live; }
    }
    bool operator()(int depth,Event event,Record& record) const {
        Guard cleanup{&record};
        ++counts->calls;
        // Same typed limit/outer-catch control required by actual CPS source.
        if (record.nodes>=record.limit) throw ParseLimit{7,depth};
        ++record.nodes;
        return event!=Event::value;
    }
};
using Callback=cx::rt::copyable_throwing_enum_callback<Event,Record>;
using NoThrow=cx::rt::copyable_enum_callback<Event,Record>;
static_assert(!noexcept(cx::rt::declval<const Callback&>().try_invoke(
    cx::rt::declval<bool&>(),1,Event::key,cx::rt::declval<Record&>())));
static_assert(noexcept(cx::rt::declval<const NoThrow&>().try_invoke(
    cx::rt::declval<bool&>(),1,Event::key,cx::rt::declval<Record&>())));
static_assert(sizeof(Predicate)<=64 && alignof(Predicate)<=16);
int main() {
    Counts counts{0,0,0,0,0,0};
    Record record{0,1,0};
    bool result=false;
    {
        Callback empty(nullptr);
        Callback empty_copy(empty);
        if (empty || empty_copy || empty.try_invoke(result,1,Event::key,record) || result) return 1;
        Predicate supplied(&counts);
        Callback first;
        if (!first.emplace(cx::rt::move(supplied)) || !first || supplied.owns ||
            counts.moves!=1 || counts.live!=1) return 2;
        const Callback& original=first;
        if (!original.try_invoke(result,1,Event::key,record) || !result ||
            record.nodes!=1 || record.unwound!=1 || counts.calls!=1) return 3;
        Callback copied(original);
        if (!copied || counts.copies!=1 || counts.live!=2 || copied.try_copy_from(original)) return 4;
        Callback moved(cx::rt::move(copied));
        if (copied || !moved || counts.moves!=2 || counts.destroys!=1 ||
            counts.releases!=0 || counts.live!=2) return 5;
        bool caught=false;
        try {
            moved.try_invoke(result,3,Event::value,record);
            return 6;
        } catch (const ParseLimit& reason) {
            caught=reason.code==7 && reason.depth==3;
        }
        if (!caught || !result || !moved || !first || record.nodes!=1 ||
            record.unwound!=2 || counts.calls!=2 || counts.live!=2) return 7;
        record.limit=2;
        if (!original.try_invoke(result,2,Event::value,record) || result ||
            record.nodes!=2 || record.unwound!=3 || counts.calls!=3) return 8;
        caught=false;
        try {
            // A separate owned const copy must be destroyed during unwinding.
            const Callback temporary(original);
            temporary.try_invoke(result,5,Event::object_start,record);
            return 9;
        } catch (const ParseLimit& reason) {
            caught=reason.code==7 && reason.depth==5;
        }
        if (!caught || result || counts.copies!=2 || counts.releases!=1 ||
            counts.live!=2 || counts.destroys!=2 || counts.calls!=4 ||
            record.nodes!=2 || record.unwound!=4) return 10;
        moved.reset(); moved.reset();
        if (moved || moved.try_invoke(result,8,Event::key,record) || result ||
            counts.live!=1 || counts.releases!=2 || counts.destroys!=3) return 11;
    }
    if (counts.copies!=2 || counts.moves!=2 || counts.destroys!=5 ||
        counts.releases!=3 || counts.calls!=4 || counts.live!=0 ||
        record.nodes!=2 || record.unwound!=4) return 12;
    return 42;
}
