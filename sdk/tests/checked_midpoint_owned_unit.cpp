// SPDX-License-Identifier: Apache-2.0
#include <cx/checked_midpoint.hpp>

#include <cassert>
#include <limits>
#include <span>
#include <type_traits>

namespace {

template<class T>
constexpr bool integer_cases() {
    constexpr T lo = (std::numeric_limits<T>::min)();
    constexpr T hi = (std::numeric_limits<T>::max)();
    if (cx::checked_midpoint(lo, lo) != lo || cx::checked_midpoint(hi, hi) != hi)
        return false;
    if (cx::checked_midpoint(T{2}, T{5}) != T{3} ||
        cx::checked_midpoint(T{5}, T{2}) != T{4})
        return false;
    if constexpr (std::is_signed_v<T>) {
        return cx::checked_midpoint(lo, hi) == T{-1} &&
               cx::checked_midpoint(hi, lo) == T{0} &&
               cx::checked_midpoint(T{-4}, T{-1}) == T{-3} &&
               cx::checked_midpoint(T{-1}, T{-4}) == T{-2};
    } else {
        return cx::checked_midpoint(lo, hi) == static_cast<T>(hi / T{2}) &&
               cx::checked_midpoint(hi, lo) == static_cast<T>(hi - hi / T{2});
    }
}

static_assert(integer_cases<signed char>());
static_assert(integer_cases<unsigned char>());
static_assert(integer_cases<short>());
static_assert(integer_cases<unsigned short>());
static_assert(integer_cases<int>());
static_assert(integer_cases<unsigned>());
static_assert(integer_cases<long>());
static_assert(integer_cases<unsigned long>());
static_assert(integer_cases<long long>());
static_assert(integer_cases<unsigned long long>());
static_assert(!cx::midpoint_integer<bool>);

template<class T>
constexpr bool floating_cases() {
    constexpr T hi = (std::numeric_limits<T>::max)();
    constexpr T lo = (std::numeric_limits<T>::min)();
    if (cx::checked_midpoint(T{2}, T{5}) != T{3.5} ||
        cx::checked_midpoint(hi, hi) != hi ||
        cx::checked_midpoint(-hi, hi) != T{0} ||
        cx::checked_midpoint(lo, lo) != lo)
        return false;
    if constexpr (std::numeric_limits<T>::has_infinity) {
        constexpr T inf = std::numeric_limits<T>::infinity();
        if (cx::checked_midpoint(T{1}, inf) != inf ||
            cx::checked_midpoint(-inf, -inf) != -inf)
            return false;
    }
    return true;
}

static_assert(floating_cases<float>());
static_assert(floating_cases<double>());
static_assert(floating_cases<long double>());

constexpr bool span_cases() {
    int values[5]{};
    const auto range = std::span{values};
    return cx::checked_midpoint(range, 0, 5) == values + 2 &&
           cx::checked_midpoint(range, 5, 0) == values + 3 &&
           cx::checked_midpoint(range, 5, 5) == values + 5 &&
           !cx::checked_midpoint(range, 6, 0) &&
           !cx::checked_midpoint(std::span<int>{}, 0, 0);
}

static_assert(span_cases());

} // namespace

int main() {
    assert(integer_cases<int>());
    assert(floating_cases<double>());
    assert(span_cases());
    if constexpr (std::numeric_limits<double>::has_infinity &&
                  std::numeric_limits<double>::has_quiet_NaN) {
        const double inf = std::numeric_limits<double>::infinity();
        const double nan = cx::checked_midpoint(inf, -inf);
        assert(nan != nan);
        const double input_nan = std::numeric_limits<double>::quiet_NaN();
        const double propagated = cx::checked_midpoint(1.0, input_nan);
        assert(propagated != propagated);
    }
    return 0;
}
