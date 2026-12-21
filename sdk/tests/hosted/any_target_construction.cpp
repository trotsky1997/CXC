#include <ranges>
#include <type_traits>
#include <utility>

namespace rg = std::ranges;
using O = rg::any_view_options;
using Wrapped = rg::any_view<int, O::forward | O::copyable>;

struct Counts {
    int copies = 0;
    int moves = 0;
    bool fail_move = false;
    bool fail_copy = false;
};

struct Traced : rg::view_interface<Traced> {
    Counts* counts;
    int* first;
    constexpr Traced(Counts& c, int* p) : counts(&c), first(p) {}
    constexpr Traced(const Traced& old) : counts(old.counts), first(old.first) {
        ++counts->copies;
        if (counts->fail_copy) throw 11;
    }
    constexpr Traced(Traced&& old) : counts(old.counts), first(old.first) {
        ++counts->moves;
        if (counts->fail_move) throw 12;
    }
    constexpr Traced& operator=(const Traced&) = default;
    constexpr Traced& operator=(Traced&&) = default;
    constexpr int* begin() const { return first; }
    constexpr int* end() const { return first + 2; }
};

static_assert(rg::view<Traced> && std::copyable<Traced>);
static_assert(rg::forward_range<Wrapped> && std::copyable<Wrapped>);

constexpr int exercise(int input) {
    int data[] = {input, 9};
    Counts c;
    Traced source(c, data);
    // Constructing from an lvalue can copy the target without moving it.
    c.fail_move = true;
    Wrapped a(source);
    if (c.copies != 1 || c.moves != 0 || *a.begin() != input) return 1;
    Wrapped b(a);
    if (c.copies != 2 || c.moves != 0) return 2;
    b = a;
    if (c.copies != 3 || c.moves != 0) return 3;
    auto& alias = b;
    b = alias;
    if (c.copies != 4 || c.moves != 0 || *b.begin() != input) return 4;
    c.fail_move = false;
    Wrapped from_rvalue(std::move(source));
    if (c.moves != 1 || c.copies != 4) return 5;
    Wrapped moved(std::move(from_rvalue));
    if (from_rvalue.begin() != from_rvalue.end() || *moved.begin() != input) return 6;
    auto i = moved.begin();
    auto j = i++;
    if (*i != 9 || *j != input) return 7;
    return 0;
}

static_assert(exercise(3) == 0);

int main(int argc, char**) {
    if (int rc = exercise(argc)) return rc;
    int data[] = {4, 8};
    Counts c;
    Traced source(c, data);
    Wrapped original(source);
    c.fail_copy = true;
    try {
        auto& alias = original;
        original = alias;
        return 8;
    } catch (int n) {
        if (n != 11 || c.copies != 2) return 9;
    }
    return *original.begin() != 4;
}
