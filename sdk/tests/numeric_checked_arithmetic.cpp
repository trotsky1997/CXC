// SPDX-License-Identifier: Apache-2.0
#include <cx/numeric_checked_arithmetic.hpp>

#include <cassert>
#include <limits>
#include <type_traits>

namespace {

template<class T>
concept supports_checked = requires(T a) {
    cx::checked_add(a, a);
    cx::checked_sub(a, a);
    cx::checked_mul(a, a);
};

template<class T>
concept supports_saturation = requires(T a) {
    cx::saturating_add(a, a);
    cx::saturating_sub(a, a);
    cx::saturating_mul(a, a);
};

static_assert(!supports_checked<bool> && !supports_saturation<bool>);
static_assert(!supports_checked<double> && !supports_saturation<double>);
static_assert(!supports_checked<char> && !supports_saturation<char>);
static_assert(!supports_checked<int*> && !supports_saturation<int*>);
static_assert(std::is_same_v<decltype(cx::saturating_add(1, 2)), int>);
static_assert(noexcept(cx::checked_mul(1, 2)));

template<class T>
constexpr bool check_type() {
    using L = std::numeric_limits<T>;
    constexpr T lo = L::min();
    constexpr T hi = L::max();
    auto a = cx::checked_add(hi, T{0});
    auto b = cx::checked_sub(lo, T{0});
    auto c = cx::checked_mul(hi, T{1});
    if (!a || *a != hi || !b || *b != lo || !c || *c != hi) return false;
    auto add_over = cx::checked_add(hi, T{1});
    if (add_over || add_over.error() != cx::arithmetic_error::overflow) return false;
    auto mul_over = cx::checked_mul(hi, T{2});
    if (mul_over || mul_over.error() != cx::arithmetic_error::overflow) return false;
    auto zero = cx::checked_mul(lo, T{0});
    if (!zero || *zero != 0) return false;
    if (cx::saturating_add(hi, T{1}) != hi ||
        cx::saturating_mul(hi, T{2}) != hi) return false;
    if constexpr (std::is_signed_v<T>) {
        auto sub_over = cx::checked_sub(lo, T{1});
        auto neg_over = cx::checked_mul(lo, T{-1});
        auto min_ok = cx::checked_mul(lo, T{1});
        auto cancel = cx::checked_sub(lo, lo);
        auto sum = cx::checked_add(lo, hi);
        if (sub_over || neg_over || !min_ok || *min_ok != lo ||
            !cancel || *cancel != 0 || !sum || *sum != T{-1}) return false;
        if (cx::saturating_sub(lo, T{1}) != lo ||
            cx::saturating_sub(hi, T{-1}) != hi ||
            cx::saturating_mul(lo, T{-1}) != hi ||
            cx::saturating_mul(hi, T{-2}) != lo ||
            cx::saturating_add(lo, T{-1}) != lo) return false;
    } else {
        auto under = cx::checked_sub(T{0}, T{1});
        if (under || cx::saturating_sub(T{0}, T{1}) != 0) return false;
    }
    return true;
}

constexpr bool check_mixed() {
    auto a = cx::checked_add(-5, 8u);
    auto b = cx::checked_sub(-5, 8u);
    auto c = cx::checked_mul(-3, 4u);
    auto d = cx::checked_sub(8u, -5);
    auto e = cx::checked_add(-8, 5u);
    auto f = cx::checked_mul(-3, -4L);
    auto g = cx::checked_mul(-3, 0u);
    return a && *a == 3u && !b && !c && d && *d == 13u && !e &&
           f && *f == 12L && g && *g == 0u;
}

static_assert(check_type<signed char>());
static_assert(check_type<unsigned char>());
static_assert(check_type<short>());
static_assert(check_type<unsigned short>());
static_assert(check_type<int>());
static_assert(check_type<unsigned>());
static_assert(check_type<long>());
static_assert(check_type<unsigned long>());
static_assert(check_type<long long>());
static_assert(check_type<unsigned long long>());
static_assert(check_mixed());

} // namespace

int main() {
    assert(check_type<signed char>());
    assert(check_type<unsigned char>());
    assert(check_type<short>());
    assert(check_type<unsigned short>());
    assert(check_type<int>());
    assert(check_type<unsigned>());
    assert(check_type<long>());
    assert(check_type<unsigned long>());
    assert(check_type<long long>());
    assert(check_type<unsigned long long>());
    assert(check_mixed());
}
