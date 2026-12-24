// SPDX-License-Identifier: Apache-2.0
#include <cx/copyable_function.hpp>
#include <cassert>
#include <type_traits>
#include <utility>

namespace {
struct Counter {
    int value;
    explicit Counter(int n) : value(n) {}
    int operator()(int add) { return value += add; }
};
struct ConstCounter {
    int value;
    int operator()(int add) const noexcept { return value + add; }
};
struct MoveOnly {
    MoveOnly() = default;
    MoveOnly(const MoveOnly&) = delete;
    int operator()() { return 1; }
};
}

int main() {
    std::copyable_function<int(int)> empty;
    assert(!empty);
    std::copyable_function<int(int)> first(std::in_place_type<Counter>, 4);
    assert(first(3) == 7);
    auto copied = first;
    assert(copied(2) == 9);
    assert(first(1) == 8);

    std::copyable_function<int(int)> moved(std::move(copied));
    assert(moved && !copied);
    assert(moved(1) == 10);
    moved = nullptr;
    assert(!moved);

    std::copyable_function<int(int)> other = [n = 20](int x) { return n + x; };
    first.swap(other);
    assert(first(2) == 22);
    assert(other(2) == 10);
    swap(first, other);

    std::copyable_function<int(int) const noexcept> const_fn = ConstCounter{6};
    static_assert(std::is_invocable_v<decltype(const_fn)&, int>);
    assert(const_fn(5) == 11);
    static_assert(!std::is_constructible_v<std::copyable_function<int()>, MoveOnly>);

    std::copyable_function<int(int)> assigned;
    assigned = [](int n) { return n * 2; };
    assert(assigned(6) == 12);
    assigned.reset();
    assert(!assigned);
}
