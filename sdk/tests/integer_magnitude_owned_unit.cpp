// SPDX-License-Identifier: Apache-2.0
#include <cx/integer_magnitude.hpp>

#include <limits>
#include <type_traits>

namespace {

template<class T>
concept has_magnitude = requires(T value) {
    cx::integer_magnitude(value);
    cx::checked_abs(value);
};

static_assert(!has_magnitude<bool>);
static_assert(!has_magnitude<double>);
static_assert(std::is_same_v<decltype(cx::integer_magnitude(1)), unsigned int>);
static_assert(std::is_same_v<decltype(cx::integer_magnitude(1L)), unsigned long>);
static_assert(std::is_same_v<decltype(cx::checked_abs(1)),
                             std::expected<int, cx::integer_magnitude_error>>);

template<class T>
constexpr bool signed_cases() {
    using U = std::make_unsigned_t<T>;
    constexpr T lo = (std::numeric_limits<T>::min)();
    constexpr T hi = (std::numeric_limits<T>::max)();
    constexpr U min_magnitude = static_cast<U>(U{0} - static_cast<U>(lo));
    const auto minimum = cx::checked_abs(lo);
    const auto negative = cx::checked_abs(T{-7});
    const auto zero = cx::checked_abs(T{0});
    const auto maximum = cx::checked_abs(hi);
    return !minimum && minimum.error() == cx::integer_magnitude_error::overflow &&
        negative && *negative == T{7} && zero && *zero == T{0} &&
        maximum && *maximum == hi &&
        cx::integer_magnitude(lo) == min_magnitude &&
        cx::integer_magnitude(static_cast<T>(lo + 1)) == static_cast<U>(min_magnitude - 1) &&
        cx::integer_magnitude(T{-7}) == U{7} &&
        cx::integer_magnitude(T{0}) == U{0} &&
        cx::integer_magnitude(hi) == static_cast<U>(hi);
}

template<class T>
constexpr bool unsigned_cases() {
    constexpr T hi = (std::numeric_limits<T>::max)();
    const auto maximum = cx::checked_abs(hi);
    const auto zero = cx::checked_abs(T{0});
    return maximum && *maximum == hi && zero && *zero == T{0} &&
        cx::integer_magnitude(hi) == hi && cx::integer_magnitude(T{0}) == T{0};
}

static_assert(signed_cases<signed char>());
static_assert(signed_cases<short>());
static_assert(signed_cases<int>());
static_assert(signed_cases<long>());
static_assert(signed_cases<long long>());
static_assert(unsigned_cases<unsigned char>());
static_assert(unsigned_cases<unsigned short>());
static_assert(unsigned_cases<unsigned int>());
static_assert(unsigned_cases<unsigned long>());
static_assert(unsigned_cases<unsigned long long>());
static_assert(cx::integer_magnitude(static_cast<char>(0)) == 0);
static_assert(cx::integer_magnitude(char16_t{42}) == 42);
static_assert(cx::integer_magnitude(char32_t{42}) == 42);

} // namespace

int main() {
    return signed_cases<int>() && signed_cases<long long>() &&
        unsigned_cases<unsigned int>() && unsigned_cases<unsigned long long>() &&
        cx::integer_magnitude_error_message(cx::integer_magnitude_error::overflow)[0] != '\0'
        ? 0 : 1;
}
