// SPDX-License-Identifier: Apache-2.0
#include <cx/function_ref.hpp>
#include <type_traits>
#include <utility>

namespace {
int twice(int x) noexcept { return x * 2; }
int may_throw(int x) { return x + 1; }
int global_value = 7;
int& get_value() noexcept { return global_value; }
int value_copy() noexcept { return global_value; }

struct counter {
    int value = 0;
    int operator()(int n) noexcept { return value += n; }
};
struct reader {
    int value = 4;
    int operator()(int n) const noexcept { return value + n; }
};
struct widget {
    int value = 3;
    int add(int n) const noexcept { return value + n; }
};
struct member_call {
    widget* object;
    int operator()(int n) const noexcept { return object->add(n); }
};
struct conversion {
    operator int() const noexcept(false) { return 1; }
};
struct returns_conversion {
    conversion operator()() const noexcept { return {}; }
};

using mutable_ref = std::function_ref<int(int)>;
using const_ref = std::function_ref<int(int) const>;
using safe_ref = std::function_ref<int(int) noexcept>;
using const_safe_ref = std::function_ref<int(int) const noexcept>;

static_assert(std::is_trivially_copyable_v<mutable_ref>);
static_assert(std::is_trivially_copy_assignable_v<mutable_ref>);
static_assert(!std::is_default_constructible_v<mutable_ref>);
static_assert(!std::is_constructible_v<mutable_ref, std::nullptr_t>);
static_assert(std::is_constructible_v<mutable_ref, counter&>);
static_assert(!std::is_constructible_v<mutable_ref, const counter&>);
static_assert(!std::is_constructible_v<mutable_ref, counter>);
static_assert(!std::is_constructible_v<const_ref, reader>);
static_assert(std::is_constructible_v<const_ref, const reader&>);
static_assert(!std::is_constructible_v<const_ref, counter&>);
static_assert(std::is_constructible_v<safe_ref, decltype(&twice)>);
static_assert(!std::is_constructible_v<safe_ref, decltype(&may_throw)>);
static_assert(std::is_constructible_v<mutable_ref, decltype(&may_throw)>);
static_assert(std::is_nothrow_invocable_v<const safe_ref&, int>);
static_assert(!std::is_nothrow_invocable_v<const mutable_ref&, int>);
static_assert(!std::is_constructible_v<std::function_ref<const int&()>, decltype(&value_copy)>);
static_assert(!std::is_constructible_v<std::function_ref<const int&()>, returns_conversion&>);
static_assert(!std::is_constructible_v<std::function_ref<int() noexcept>, returns_conversion&>);
static_assert(std::is_constructible_v<std::function_ref<int&() noexcept>, decltype(&get_value)>);
}

int main() {
    safe_ref function(&twice);
    if (function(6) != 12) return 1;
    auto pointer = &twice;
    mutable_ref saved(pointer);
    pointer = &may_throw;
    if (saved(4) != 8) return 2;
    mutable_ref throwing(&may_throw);
    if (throwing(4) != 5) return 3;
    mutable_ref function_name(twice);
    if (function_name(3) != 6) return 4;

    counter state;
    const mutable_ref first(state);
    mutable_ref second(first);
    if (first(2) != 2 || second(3) != 5 || state.value != 5) return 5;
    counter other;
    second = mutable_ref(other);
    if (second(8) != 8 || state.value != 5) return 6;

    const reader input{};
    const_safe_ref read(input);
    if (read(3) != 7) return 7;
    reader mutable_input;
    const_ref read_mutable(mutable_input);
    mutable_input.value = 9;
    if (read_mutable(1) != 10) return 8;

    widget object;
    member_call member{&object};
    const_safe_ref bound(member);
    if (bound(2) != 5) return 9;
    object.value = 10;
    if (bound(2) != 12) return 10;

    std::function_ref<int&() noexcept> reference(&get_value);
    reference() = 11;
    if (global_value != 11) return 11;
    std::function_ref<void(int)> discard(twice);
    discard(3);

    auto identity = [](int& value) noexcept -> int& { return value; };
    std::function_ref<int&(int&) const noexcept> identity_ref(identity);
    int value = 2;
    identity_ref(value) = 5;
    if (value != 5) return 12;
    return 0;
}
