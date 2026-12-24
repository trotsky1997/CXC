// SPDX-License-Identifier: Apache-2.0
#include <cx/expected_value_or.hpp>
#include <cassert>
#include <type_traits>
#include <utility>

namespace {

struct move_only {
    int value;
    constexpr explicit move_only(int n) : value(n) {}
    move_only(const move_only&) = delete;
    constexpr move_only(move_only&& other) noexcept : value(other.value) {
        other.value = -1;
    }
};

struct category {
    constexpr int operator()(int&) const { return 1; }
    constexpr int operator()(const int&) const { return 2; }
    constexpr int operator()(int&&) const { return 3; }
    constexpr int operator()(const int&&) const { return 4; }
};

struct rvalue_callable {
    constexpr int operator()() && { return 42; }
    int operator()() & = delete;
};

struct no_fallback {};

template<class X, class F>
concept has_value_or_else = requires(X&& x, F&& f) {
    cx::value_or_else(std::forward<X>(x), std::forward<F>(f));
};

template<class X, class F>
concept has_error_or_else = requires(X&& x, F&& f) {
    cx::error_or_else(std::forward<X>(x), std::forward<F>(f));
};

using result = std::expected<int, int>;
static_assert(!has_value_or_else<int, category>);
static_assert(!has_error_or_else<int, category>);
static_assert(!has_value_or_else<result, no_fallback>);
static_assert(!has_error_or_else<result, no_fallback>);
static_assert(std::is_same_v<decltype(cx::value_or_else(std::declval<result&>(), category{})), int>);
static_assert(std::is_same_v<decltype(cx::error_or_else(std::declval<result&>(), category{})), int>);

constexpr bool constexpr_checks() {
    result value(7);
    result error(std::unexpect, 9);
    const result const_value(7);
    const result const_error(std::unexpect, 9);
    if (cx::value_or_else(value, category{}) != 7 ||
        cx::error_or_else(error, category{}) != 9)
        return false;
    if (cx::value_or_else(error, category{}) != 1 ||
        cx::value_or_else(const_error, category{}) != 2 ||
        cx::value_or_else(std::move(error), category{}) != 3 ||
        cx::value_or_else(std::move(const_error), category{}) != 4)
        return false;
    if (cx::error_or_else(value, category{}) != 1 ||
        cx::error_or_else(const_value, category{}) != 2 ||
        cx::error_or_else(std::move(value), category{}) != 3 ||
        cx::error_or_else(std::move(const_value), category{}) != 4)
        return false;
    int calls = 0;
    auto fallback = [&] { ++calls; return 11; };
    if (cx::value_or_else(value, fallback) != 7 ||
        cx::error_or_else(error, fallback) != 9 || calls != 0)
        return false;
    return cx::value_or_else(error, fallback) == 11 &&
        cx::error_or_else(value, fallback) == 11 && calls == 2;
}
static_assert(constexpr_checks());

constexpr bool void_checks() {
    std::expected<void, int> success;
    std::expected<void, int> failure(std::unexpect, 5);
    int calls = 0;
    auto on_error = [&](int e) { calls += e; };
    cx::value_or_else(success, on_error);
    cx::value_or_else(failure, on_error);
    auto on_success = [&] { ++calls; return 13; };
    return cx::error_or_else(failure, on_success) == 5 &&
        cx::error_or_else(success, on_success) == 13 && calls == 6;
}
static_assert(void_checks());

static_assert(!has_value_or_else<std::expected<move_only, int>&, category>);
static_assert(!has_error_or_else<std::expected<int, move_only>&, category>);
static_assert(has_value_or_else<std::expected<move_only, int>, category>);
static_assert(has_error_or_else<std::expected<int, move_only>, category>);

} // namespace

int main() {
    assert(constexpr_checks());
    assert(void_checks());

    std::expected<move_only, int> value(std::in_place, 21);
    auto extracted = cx::value_or_else(std::move(value), rvalue_callable{});
    assert(extracted.value == 21 && value->value == -1);

    std::expected<int, move_only> error(std::unexpect, 22);
    auto extracted_error = cx::error_or_else(std::move(error), rvalue_callable{});
    assert(extracted_error.value == 22 && error.error().value == -1);

    std::expected<int, move_only> failed(std::unexpect, 23);
    auto recovered = cx::value_or_else(std::move(failed), [](move_only&& e) {
        move_only consumed(std::move(e));
        return consumed.value;
    });
    assert(recovered == 23 && failed.error().value == -1);

    std::expected<move_only, int> succeeded(std::in_place, 24);
    auto converted = cx::error_or_else(std::move(succeeded), [](move_only&& v) {
        move_only consumed(std::move(v));
        return consumed.value;
    });
    assert(converted == 24 && succeeded->value == -1);

    result failure(std::unexpect, 1);
    assert(cx::value_or_else(failure, rvalue_callable{}) == 42);
    result success(1);
    assert(cx::error_or_else(success, rvalue_callable{}) == 42);
}
