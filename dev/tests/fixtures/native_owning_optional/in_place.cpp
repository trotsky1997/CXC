// SPDX-License-Identifier: Apache-2.0
#include <optional>
#include <stop_token>
#include <type_traits>
#include <utility>
#include <stdexcept>

struct Notify {
    int* hits;
    void operator()() noexcept { ++*hits; }
};
using Subscription = std::optional<std::stop_callback<Notify>>;
static_assert(!std::is_copy_constructible_v<Subscription>);
static_assert(!std::is_move_constructible_v<Subscription>);
static_assert(!std::is_copy_assignable<Subscription>::value);
static_assert(!std::is_move_assignable<Subscription>::value);

struct MoveOnly {
    int n;
    explicit MoveOnly(int x) : n(x) { if (x < 0) throw std::invalid_argument("negative"); }
    MoveOnly(const MoveOnly&) = delete;
    MoveOnly& operator=(const MoveOnly&) = delete;
    MoveOnly(MoveOnly&&) noexcept = default;
    MoveOnly& operator=(MoveOnly&&) noexcept = default;
};
using Choice = std::optional<MoveOnly>;
static_assert(!std::is_copy_constructible_v<Choice>);
static_assert(!std::is_copy_assignable<Choice>::value);
static_assert(std::is_move_constructible_v<Choice>);
static_assert(std::is_move_assignable<Choice>::value);
int main() {
    int hits = 0;
    std::stop_source source;
    Subscription active(std::in_place, source.get_token(), Notify{&hits});
    Subscription cancelled;
    cancelled.emplace(source.get_token(), Notify{&hits});
    cancelled.reset();
    if (!active || cancelled || hits != 0) return 1;
    if (!source.request_stop() || hits != 1) return 2;
    active.reset();
    active.emplace(source.get_token(), Notify{&hits});
    if (hits != 2 || source.request_stop()) return 3;
    Choice a{std::in_place, 19};
    Choice b(std::move(a));
    if (!a || b.value().n != 19) return 4;
    Choice c;
    c = std::move(b);
    if (!b || c->n != 19) return 5;
    try { c.emplace(-1); return 6; } catch (const std::invalid_argument&) {}
    if (c) return 7;
    try { (void)c.value(); return 8; } catch (const std::bad_optional_access&) {}
    std::optional<int> value(std::in_place, 42);
    return value.value_or(0);
}
