// SPDX-License-Identifier: Apache-2.0
#include <any>
#include <cassert>
#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>

namespace {
struct tracked {
    static inline int alive = 0;
    int value;
    explicit tracked(int n) : value(n) { ++alive; }
    tracked(const tracked& other) : value(other.value) { ++alive; }
    tracked(tracked&& other) noexcept : value(other.value) { other.value = -1; ++alive; }
    tracked& operator=(const tracked&) = default;
    ~tracked() { --alive; }
};
struct list_value {
    int sum;
    list_value(std::initializer_list<int> values, int base) : sum(base) {
        for (int value : values) sum += value;
    }
};
struct no_assignment {
    int value;
    explicit no_assignment(int n) : value(n) {}
    no_assignment(const no_assignment&) = default;
    no_assignment& operator=(const no_assignment&) = delete;
};
struct alignas(128) aligned_value { int value = 5; };
struct failed_value {
    explicit failed_value(int) {
#if defined(__cpp_exceptions)
        throw 9;
#endif
    }
};
}

int main() {
    using std::any;
    using std::any_cast;
    using std::in_place_type;

    {
        any empty;
        assert(!empty && !empty.has_value());
        assert(any_cast<int>(&empty) == nullptr);

        any value(in_place_type<int>, 17);
        assert(any_cast<int>(&value) && *any_cast<int>(&value) == 17);
        assert(any_cast<long>(&value) == nullptr);
        assert(any_cast<int>(value) == 17);
        any qualified(in_place_type<const int>, 12);
        assert(any_cast<int>(qualified) == 12);
        auto listed = std::make_any<std::vector<int>>({1,2,3});
        assert(any_cast<const std::vector<int>&>(listed).size() == 3);

        any copied(value);
        any moved(std::move(copied));
        assert(!copied && any_cast<int>(moved) == 17);
        moved.emplace<list_value>({1, 2, 3}, 4);
        assert(any_cast<list_value&>(moved).sum == 10);

        any made = std::make_any<tracked>(9);
        assert(tracked::alive == 1);
        any clone = made;
        assert(tracked::alive == 2);
        any destination;
        destination = std::move(clone);
        assert(!clone && tracked::alive == 2);
        destination.reset();
        assert(tracked::alive == 1);
        made.emplace<int>(33);
        assert(tracked::alive == 0 && any_cast<int>(made) == 33);

        any other(in_place_type<int>, 44);
        made.swap(other);
        assert(any_cast<int>(made) == 44 && any_cast<int>(other) == 33);
        swap(made, other);
        assert(any_cast<int>(made) == 33 && any_cast<int>(other) == 44);

        no_assignment source(21);
        made = source;
        assert(any_cast<no_assignment&>(made).value == 21);
        made.emplace<aligned_value>();
        assert(reinterpret_cast<std::uintptr_t>(any_cast<aligned_value>(&made)) % alignof(aligned_value) == 0);
#if defined(__cpp_exceptions)
        bool caught = false;
        try { (void)any_cast<int>(made); }
        catch (const std::bad_any_cast&) { caught = true; }
        assert(caught && any_cast<aligned_value>(&made));
        caught = false;
        try { made.emplace<failed_value>(1); }
        catch (int value) { caught = value == 9; }
        assert(caught && !made.has_value());
#endif
    }
    assert(tracked::alive == 0);
}
