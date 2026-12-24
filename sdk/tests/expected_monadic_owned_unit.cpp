// SPDX-License-Identifier: Apache-2.0
#include <expected>
#include <concepts>
#include <type_traits>
#include <utility>

namespace cx::tests {

struct MoveOnlyValue {
    int v = 0;
    constexpr explicit MoveOnlyValue(int val) noexcept : v(val) {}
    MoveOnlyValue(const MoveOnlyValue&) = delete;
    MoveOnlyValue& operator=(const MoveOnlyValue&) = delete;
    constexpr MoveOnlyValue(MoveOnlyValue&& other) noexcept : v(other.v) {
        other.v = -1;
    }
    constexpr MoveOnlyValue& operator=(MoveOnlyValue&& other) noexcept {
        v = other.v;
        other.v = -1;
        return *this;
    }
    constexpr ~MoveOnlyValue() = default;
};

struct MoveOnlyError {
    int code = 0;
    constexpr explicit MoveOnlyError(int c) noexcept : code(c) {}
    MoveOnlyError(const MoveOnlyError&) = delete;
    MoveOnlyError& operator=(const MoveOnlyError&) = delete;
    constexpr MoveOnlyError(MoveOnlyError&& other) noexcept : code(other.code) {
        other.code = -999;
    }
    constexpr MoveOnlyError& operator=(MoveOnlyError&& other) noexcept {
        code = other.code;
        other.code = -999;
        return *this;
    }
    constexpr ~MoveOnlyError() = default;
};

struct MoveOnlyCallable {
    int factor = 1;
    constexpr explicit MoveOnlyCallable(int f) noexcept : factor(f) {}
    MoveOnlyCallable(const MoveOnlyCallable&) = delete;
    MoveOnlyCallable& operator=(const MoveOnlyCallable&) = delete;
    constexpr MoveOnlyCallable(MoveOnlyCallable&& other) noexcept : factor(other.factor) {
        other.factor = 0;
    }
    constexpr MoveOnlyCallable& operator=(MoveOnlyCallable&& other) noexcept {
        factor = other.factor;
        other.factor = 0;
        return *this;
    }
    constexpr int operator()(MoveOnlyValue&& x) const noexcept {
        return x.v * factor;
    }
};

struct CategoryProbe {
    constexpr int operator()(int&) const noexcept { return 1; }
    constexpr int operator()(const int&) const noexcept { return 2; }
    constexpr int operator()(int&&) const noexcept { return 3; }
    constexpr int operator()(const int&&) const noexcept { return 4; }
};

constexpr bool expected_monadic_and_then() {
    std::expected<int, int> ok(6);
    auto doubled = cx::and_then(ok, [](int x) -> std::expected<long, int> {
        return static_cast<long>(x * 2);
    });
    if (!doubled.has_value() || *doubled != 12L) return false;

    auto failed = cx::and_then(ok, [](int) -> std::expected<long, int> {
        return std::unexpected(404);
    });
    if (failed.has_value() || failed.error() != 404) return false;

    bool called = false;
    std::expected<int, int> err(std::unexpect, 77);
    auto skipped = cx::and_then(err, [&called](int x) -> std::expected<long, int> {
        called = true;
        return static_cast<long>(x);
    });
    if (called || skipped.has_value() || skipped.error() != 77) return false;

    std::expected<void, int> void_ok{};
    auto from_void = cx::and_then(void_ok, []() -> std::expected<int, int> { return 9; });
    if (!from_void.has_value() || *from_void != 9) return false;

    auto to_void = cx::and_then(ok, [](int) -> std::expected<void, int> { return {}; });
    if (!to_void.has_value()) return false;

    std::expected<void, int> void_err(std::unexpect, 55);
    auto void_skipped = cx::and_then(void_err, [&called]() -> std::expected<int, int> {
        called = true;
        return 1;
    });
    return !called && !void_skipped.has_value() && void_skipped.error() == 55;
}

constexpr bool expected_monadic_transform() {
    std::expected<int, int> ok(4);
    auto scaled = cx::transform(ok, [](int x) -> long { return x * 5L; });
    if (!scaled.has_value() || *scaled != 20L) return false;

    int side_effect = 0;
    auto void_res = cx::transform(ok, [&side_effect](int x) { side_effect = x + 1; });
    static_assert(std::same_as<decltype(void_res), std::expected<void, int>>);
    if (!void_res.has_value() || side_effect != 5) return false;

    bool called = false;
    std::expected<int, int> err(std::unexpect, -3);
    auto err_val = cx::transform(err, [&called](int x) { called = true; return x + 1; });
    auto err_void = cx::transform(err, [&called](int) { called = true; });
    if (called || err_val.has_value() || err_val.error() != -3) return false;
    if (err_void.has_value() || err_void.error() != -3) return false;

    std::expected<void, int> void_ok{};
    auto void_to_int = cx::transform(void_ok, []() { return 42; });
    if (!void_to_int.has_value() || *void_to_int != 42) return false;

    int void_effect = 0;
    auto void_to_void = cx::transform(void_ok, [&void_effect]() { void_effect = 8; });
    static_assert(std::same_as<decltype(void_to_void), std::expected<void, int>>);
    if (!void_to_void.has_value() || void_effect != 8) return false;

    std::expected<void, int> void_err(std::unexpect, 19);
    auto void_err_out = cx::transform(void_err, [&called]() { called = true; return 1; });
    return !called && !void_err_out.has_value() && void_err_out.error() == 19;
}

constexpr bool expected_monadic_transform_error() {
    bool called = false;
    std::expected<int, int> ok(15);
    auto ok_out = cx::transform_error(ok, [&called](int e) -> long {
        called = true;
        return static_cast<long>(e);
    });
    static_assert(std::same_as<decltype(ok_out), std::expected<int, long>>);
    if (called || !ok_out.has_value() || *ok_out != 15) return false;

    std::expected<int, int> err(std::unexpect, 12);
    auto err_out = cx::transform_error(err, [](int e) -> long { return e * 10L; });
    if (err_out.has_value() || err_out.error() != 120L) return false;

    std::expected<void, int> void_ok{};
    auto void_ok_out = cx::transform_error(void_ok, [&called](int e) -> long {
        called = true;
        return static_cast<long>(e);
    });
    static_assert(std::same_as<decltype(void_ok_out), std::expected<void, long>>);
    if (called || !void_ok_out.has_value()) return false;

    std::expected<void, int> void_err(std::unexpect, 7);
    auto void_err_out = cx::transform_error(void_err, [](int e) -> long { return e + 3L; });
    return !void_err_out.has_value() && void_err_out.error() == 10L;
}

constexpr bool expected_monadic_or_else() {
    bool called = false;
    std::expected<int, int> ok(33);
    auto ok_out = cx::or_else(ok, [&called](int) -> std::expected<int, long> {
        called = true;
        return 0;
    });
    static_assert(std::same_as<decltype(ok_out), std::expected<int, long>>);
    if (called || !ok_out.has_value() || *ok_out != 33) return false;

    std::expected<int, int> err(std::unexpect, 8);
    auto recovered = cx::or_else(err, [](int e) -> std::expected<int, long> {
        return e + 100;
    });
    if (!recovered.has_value() || *recovered != 108) return false;

    auto re_errored = cx::or_else(err, [](int e) -> std::expected<int, long> {
        return std::unexpected(static_cast<long>(-e));
    });
    if (re_errored.has_value() || re_errored.error() != -8L) return false;

    std::expected<void, int> void_ok{};
    auto void_ok_out = cx::or_else(void_ok, [&called](int) -> std::expected<void, long> {
        called = true;
        return {};
    });
    if (called || !void_ok_out.has_value()) return false;

    std::expected<void, int> void_err(std::unexpect, 4);
    auto void_recovered = cx::or_else(void_err, [](int) -> std::expected<void, long> {
        return {};
    });
    auto void_re_errored = cx::or_else(void_err, [](int e) -> std::expected<void, long> {
        return std::unexpected(static_cast<long>(e * 2));
    });
    return void_recovered.has_value() && !void_re_errored.has_value() && void_re_errored.error() == 8L;
}

constexpr bool expected_monadic_move_only() {
    std::expected<MoveOnlyValue, MoveOnlyError> val_ok(std::in_place, 21);
    auto transformed = cx::transform(std::move(val_ok), MoveOnlyCallable{2});
    if (!transformed.has_value() || *transformed != 42) return false;

    std::expected<MoveOnlyValue, MoveOnlyError> val_ok2(std::in_place, 7);
    auto chained = std::move(val_ok2)
        | cx::and_then([](MoveOnlyValue&& m) -> std::expected<MoveOnlyValue, MoveOnlyError> {
            return MoveOnlyValue{m.v + 3};
        })
        | cx::transform_error([](MoveOnlyError&& e) { return MoveOnlyError{e.code + 1}; })
        | cx::or_else([](MoveOnlyError&&) -> std::expected<MoveOnlyValue, MoveOnlyError> {
            return MoveOnlyValue{0};
        })
        | cx::transform(MoveOnlyCallable{5});
    if (!chained.has_value() || *chained != 50) return false;

    std::expected<MoveOnlyValue, MoveOnlyError> val_err(std::unexpect, 13);
    auto err_flow = std::move(val_err)
        | cx::transform([](MoveOnlyValue&& m) { return m.v; })
        | cx::transform_error([](MoveOnlyError&& e) { return MoveOnlyError{e.code * 2}; })
        | cx::or_else([](MoveOnlyError&& e) -> std::expected<int, MoveOnlyError> {
            return e.code + 4;
        });
    if (!err_flow.has_value() || *err_flow != 30) return false;

    std::expected<void, MoveOnlyError> void_err(std::unexpect, 5);
    auto void_err_flow = std::move(void_err)
        | cx::and_then([]() -> std::expected<int, MoveOnlyError> { return 1; })
        | cx::transform_error([](MoveOnlyError&& e) { return MoveOnlyError{e.code + 10}; });
    return !void_err_flow.has_value() && void_err_flow.error().code == 15;
}

constexpr bool expected_monadic_forwarding_and_pipes() {
    std::expected<int, int> lval(1);
    const std::expected<int, int> clval(1);
    std::expected<int, int> rval(1);
    const std::expected<int, int> crval(1);

    if (*cx::transform(lval, CategoryProbe{}) != 1) return false;
    if (*cx::transform(clval, CategoryProbe{}) != 2) return false;
    if (*cx::transform(std::move(rval), CategoryProbe{}) != 3) return false;
    if (*cx::transform(std::move(crval), CategoryProbe{}) != 4) return false;

    auto err_lval = std::expected<int, int>(std::unexpect, 2);
    const auto err_clval = std::expected<int, int>(std::unexpect, 2);
    auto err_rval = std::expected<int, int>(std::unexpect, 2);
    const auto err_crval = std::expected<int, int>(std::unexpect, 2);

    if (cx::transform_error(err_lval, CategoryProbe{}).error() != 1) return false;
    if (cx::transform_error(err_clval, CategoryProbe{}).error() != 2) return false;
    if (cx::transform_error(std::move(err_rval), CategoryProbe{}).error() != 3) return false;
    if (cx::transform_error(std::move(err_crval), CategoryProbe{}).error() != 4) return false;

    auto step = cx::transform([](int x) { return x + 2; });
    auto piped = std::expected<int, int>(3)
        | step
        | cx::and_then([](int x) -> std::expected<void, int> {
            if (x == 5) return {};
            return std::unexpected(-1);
        })
        | cx::transform([]() { return 99; });
    return piped.has_value() && *piped == 99;
}

struct ImmovableResult {
    int value;
    constexpr explicit ImmovableResult(int input) : value(input) {}
    ImmovableResult(const ImmovableResult&) = delete;
    ImmovableResult(ImmovableResult&&) = delete;
};
constexpr bool expected_monadic_immovable_results() {
    std::expected<int, int> value(42);
    auto result = cx::transform(value, [](int number) { return ImmovableResult(number); });
    std::expected<void, int> error(std::unexpect, 7);
    auto mapped = cx::transform_error(error, [](int number) { return ImmovableResult(number); });
    return result && result->value == 42 && !mapped && mapped.error().value == 7;
}
static_assert(expected_monadic_immovable_results());
static_assert(expected_monadic_and_then());
static_assert(expected_monadic_transform());
static_assert(expected_monadic_transform_error());
static_assert(expected_monadic_or_else());
static_assert(expected_monadic_move_only());
static_assert(expected_monadic_forwarding_and_pipes());

// Entry point for the project's unit-test runner.
bool expected_monadic_owned_unit() {
    return expected_monadic_and_then() &&
           expected_monadic_transform() &&
           expected_monadic_transform_error() &&
           expected_monadic_or_else() &&
           expected_monadic_move_only() &&
           expected_monadic_forwarding_and_pipes() && expected_monadic_immovable_results();
}

} // namespace cx::tests

int main() { return cx::tests::expected_monadic_owned_unit() ? 0 : 1; }
