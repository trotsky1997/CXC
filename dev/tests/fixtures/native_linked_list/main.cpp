// SPDX-License-Identifier: Apache-2.0
#include <list>
#include <memory>
#include <type_traits>
#include <utility>
#include <stdexcept>
#include <forward_list>

struct Payload {
    int id;
    int* live;
    Payload(int value, int* count) : id(value), live(count) {
        if (id < 0) throw std::invalid_argument("negative");
        ++*live;
    }
    Payload(const Payload&) = delete;
    ~Payload() noexcept { --*live; }
};
enum class Id : unsigned { first };
union Choice { unsigned i; float f; };
struct Args { unsigned index; };
struct Left { int left = 3; };
struct Right { int right = 9; };
struct Both : Left, Right {};
struct Call { unsigned operator()(int) & { return 42; } };
static_assert(std::is_invocable_r_v<long,Call&,int>);
static_assert(std::is_invocable_r_v<void,Call&,int>);
static_assert(!std::is_invocable_r_v<void,Call,int>);
static_assert(!std::is_invocable_r_v<int*,Call&,int>);
static_assert(!std::is_invocable_v<Call&,int,int>);
static_assert(std::is_same_v<std::invoke_result_t<Call&,int>,unsigned>);
static_assert(std::is_same_v<std::underlying_type_t<Id>,unsigned>);
static_assert(std::is_enum_v<Id> && !std::is_enum_v<Args>);
static_assert(std::is_member_object_pointer_v<decltype(&Args::index)>);
static_assert(std::is_volatile_v<volatile int> && std::is_arithmetic_v<unsigned>);
static_assert(std::is_union_v<Choice> && !std::is_class_v<Choice>);
static_assert(std::is_class_v<Args> && std::is_aggregate_v<Args>);
static_assert(std::is_default_constructible_v<Args> && std::is_array_v<char[2]>);
static_assert(std::is_floating_point_v<const double>);

int main() {
    auto both = std::make_shared<Both>();
    std::shared_ptr<Right> right = both;
    if (static_cast<void*>(both.get()) == static_cast<void*>(right.get()) ||
        both != right || right != both || right->right != 9) return 13;
    auto another = std::make_shared<Both>();
    if (right == another || another == right) return 14;
    int live = 0;
    {
        std::list<Payload> source;
        auto it = source.emplace(source.end(), 1, &live);
        auto* first = &*it;
        source.emplace_back(2, &live);
        try { source.emplace_back(-3, &live); return 1; } catch (const std::invalid_argument&) {}
        if (source.size() != 2 || live != 2) return 2;
        std::list<Payload> batch;
        batch.splice(batch.end(), source);
        if (!source.empty() || batch.size() != 2 || &batch.front() != first || it->id != 1) return 3;
        auto next = batch.erase(it);
        if (live != 1 || next->id != 2) return 4;
        source.splice(source.end(), batch, next);
        if (source.back().id != 2 || !batch.empty()) return 5;
    }
    if (live) return 6;
    std::list<int> values{1, 2, 2, 3};
    std::list<int> clone(values);
    if (clone != values || clone.remove(2) != 2 || values.size() != 4) return 7;
    clone.reverse();
    if (clone.front() != 3 || *clone.rbegin() != 1) return 8;
    clone.sort();
    if (clone.front() != 1 || clone.back() != 3 || values.unique() != 1) return 9;
    auto pending = std::move(clone);
    pending.pop_front();
    if (pending.size() != 1 || pending.front() != 3) return 10;
    std::list<std::shared_ptr<int>> waiters;
    auto owner = std::make_shared<int>(42);
    auto ticket = waiters.insert(waiters.end(), owner);
    waiters.insert(waiters.end(), owner);
    waiters.erase(ticket);
    if (waiters.size() != 1 || *waiters.front() != 42 || waiters.remove(owner) != 1) return 11;
    return waiters.empty() ? 42 : 12;
}
