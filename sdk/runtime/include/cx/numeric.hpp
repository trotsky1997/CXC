// SPDX-License-Identifier: Apache-2.0
#ifndef CX_NUMERIC_HPP
#define CX_NUMERIC_HPP

#if __STDC_HOSTED__
#include_next <numeric>
#else
#ifndef _GLIBCXX_NUMERIC
#define _GLIBCXX_NUMERIC 1
#endif
#ifndef _STL_NUMERIC_H
#define _STL_NUMERIC_H 1
#endif
#include <iterator>
#include <type_traits>
#include <limits>
#include <utility>
#include <functional>

namespace cx::detail::numeric {
template<class T>
constexpr auto unsigned_magnitude(T value) noexcept {
    using U = std::make_unsigned_t<T>;
    return value < 0 ? static_cast<U>(-(value + 1)) + U(1) : static_cast<U>(value);
}

template<class T>
constexpr bool is_negative(T value) noexcept {
    if constexpr (std::is_signed_v<T>) return value < 0;
    else return false;
}

template<class T>
constexpr T midpoint_integral(T a, T b) noexcept {
    using U=std::make_unsigned_t<T>;
    if(a<=b){const U distance=U(b)-U(a);return static_cast<T>(a+static_cast<T>(distance/2));}
    const U distance=U(a)-U(b);return static_cast<T>(a-static_cast<T>(distance/2));
}
}

namespace std {

template<class M, class N>
constexpr common_type_t<M, N> gcd(M m, N n) {
    static_assert(is_integral_v<M> && is_integral_v<N> && !is_same_v<remove_cv_t<M>, bool> && !is_same_v<remove_cv_t<N>, bool>,
                  "std::gcd requires non-bool integer types");
    using C = common_type_t<M, N>;
    using U = make_unsigned_t<C>;
    U a = static_cast<U>(cx::detail::numeric::unsigned_magnitude(m));
    U b = static_cast<U>(cx::detail::numeric::unsigned_magnitude(n));
    if constexpr(is_signed_v<C>)if(a>U(numeric_limits<C>::max())||b>U(numeric_limits<C>::max()))__builtin_trap();
    while (b != 0) { U r = static_cast<U>(a % b); a = b; b = r; }
    return static_cast<C>(a);
}

template<class M, class N>
constexpr common_type_t<M, N> lcm(M m, N n) {
    static_assert(is_integral_v<M> && is_integral_v<N> && !is_same_v<remove_cv_t<M>, bool> && !is_same_v<remove_cv_t<N>, bool>,
                  "std::lcm requires non-bool integer types");
    using C = common_type_t<M, N>;
    using U = make_unsigned_t<C>;
    U a = static_cast<U>(cx::detail::numeric::unsigned_magnitude(m));
    U b = static_cast<U>(cx::detail::numeric::unsigned_magnitude(n));
    if constexpr(is_signed_v<C>)if(a>U(numeric_limits<C>::max())||b>U(numeric_limits<C>::max()))__builtin_trap();
    if (a == 0 || b == 0) return C(0);
    U x = a, y = b;
    while (y != 0) { U r = static_cast<U>(x % y); x = y; y = r; }
    const U reduced=a/x;
    if(reduced>U(numeric_limits<C>::max())/b)__builtin_trap();
    return static_cast<C>(reduced*b);
}

template<class T>
constexpr enable_if_t<is_arithmetic_v<T> && !is_same_v<T,bool> && is_same_v<T, remove_cv_t<T>>, T>
midpoint(T a, T b) noexcept {
    if constexpr (is_integral_v<T>) {
        return cx::detail::numeric::midpoint_integral(a, b);
    } else {
        constexpr T low=numeric_limits<T>::min()*2,high=numeric_limits<T>::max()/2;
        const T aa=a<0?-a:a,bb=b<0?-b:b;
        if(aa<=high&&bb<=high)return (a+b)/2;
        if(aa<low)return a+b/2;
        if(bb<low)return a/2+b;
        return a/2+b/2;
    }
}

template<class T>
constexpr T* midpoint(T* a, T* b) noexcept {
    return a + (b - a) / 2;
}

template<class ForwardIt, class T>
constexpr void iota(ForwardIt first, ForwardIt last, T value) {
    for (; first != last; ++first, ++value) *first = value;
}

template<class InputIt, class T>
constexpr T accumulate(InputIt first, InputIt last, T init) {
    for (; first != last; ++first) init = std::move(init) + *first;
    return init;
}
template<class InputIt, class T, class BinaryOperation>
constexpr T accumulate(InputIt first, InputIt last, T init, BinaryOperation op) {
    for (; first != last; ++first) init = op(std::move(init), *first);
    return init;
}

template<class InputIt1, class InputIt2, class T>
constexpr T inner_product(InputIt1 first1, InputIt1 last1, InputIt2 first2, T init) {
    for (; first1 != last1; ++first1, ++first2) init = std::move(init) + (*first1 * *first2);
    return init;
}
template<class InputIt1, class InputIt2, class T, class SumOperation, class ProductOperation>
constexpr T inner_product(InputIt1 first1, InputIt1 last1, InputIt2 first2, T init, SumOperation sum, ProductOperation product) {
    for (; first1 != last1; ++first1, ++first2) init = sum(std::move(init), product(*first1, *first2));
    return init;
}

template<class InputIt, class OutputIt>
constexpr OutputIt adjacent_difference(InputIt first, InputIt last, OutputIt result) {
    if (first == last) return result;
    typename iterator_traits<InputIt>::value_type previous = *first;
    *result = previous;
    ++result;
    while (++first != last) {
        auto current = *first;
        *result = current - std::move(previous);
        previous = std::move(current);
        ++result;
    }
    return result;
}
template<class InputIt, class OutputIt, class BinaryOperation>
constexpr OutputIt adjacent_difference(InputIt first, InputIt last, OutputIt result, BinaryOperation op) {
    if (first == last) return result;
    typename iterator_traits<InputIt>::value_type previous = *first;
    *result = previous;
    ++result;
    while (++first != last) {
        auto current = *first;
        *result = op(current, std::move(previous));
        previous = std::move(current);
        ++result;
    }
    return result;
}

template<class InputIt, class OutputIt>
constexpr OutputIt partial_sum(InputIt first, InputIt last, OutputIt result) {
    if (first == last) return result;
    typename iterator_traits<InputIt>::value_type sum = *first;
    *result = sum;
    ++result;
    while (++first != last) { sum = std::move(sum) + *first; *result = sum; ++result; }
    return result;
}
template<class InputIt, class OutputIt, class BinaryOperation>
constexpr OutputIt partial_sum(InputIt first, InputIt last, OutputIt result, BinaryOperation op) {
    if (first == last) return result;
    typename iterator_traits<InputIt>::value_type sum = *first;
    *result = sum;
    ++result;
    while (++first != last) { sum = op(std::move(sum), *first); *result = sum; ++result; }
    return result;
}

template<class InputIt, class T>
constexpr T reduce(InputIt first, InputIt last, T init) {
    for (; first != last; ++first) init = std::move(init) + *first;
    return init;
}
template<class InputIt>
constexpr typename iterator_traits<InputIt>::value_type reduce(InputIt first, InputIt last) {
    using T = typename iterator_traits<InputIt>::value_type;
    return std::reduce(first, last, T{});
}
template<class InputIt, class T, class BinaryOperation>
constexpr T reduce(InputIt first, InputIt last, T init, BinaryOperation op) {
    for (; first != last; ++first) init = op(std::move(init), *first);
    return init;
}

template<class InputIt1, class InputIt2, class T>
constexpr T transform_reduce(InputIt1 first1, InputIt1 last1, InputIt2 first2, T init) {
    for (; first1 != last1; ++first1, ++first2) init = std::move(init) + (*first1 * *first2);
    return init;
}
template<class InputIt1, class InputIt2, class T, class BinaryOperation1, class BinaryOperation2>
constexpr T transform_reduce(InputIt1 first1, InputIt1 last1, InputIt2 first2, T init, BinaryOperation1 reduce_op, BinaryOperation2 transform_op) {
    for (; first1 != last1; ++first1, ++first2) init = reduce_op(std::move(init), transform_op(*first1, *first2));
    return init;
}
template<class InputIt, class T, class BinaryOperation, class UnaryOperation>
constexpr T transform_reduce(InputIt first, InputIt last, T init, BinaryOperation reduce_op, UnaryOperation transform_op) {
    for (; first != last; ++first) init = reduce_op(std::move(init), transform_op(*first));
    return init;
}

template<class InputIt, class OutputIt, class BinaryOperation>
constexpr OutputIt inclusive_scan(InputIt first, InputIt last, OutputIt result, BinaryOperation op) {
    if (first == last) return result;
    typename iterator_traits<InputIt>::value_type sum = *first;
    *result++ = sum;
    while (++first != last) { sum = op(std::move(sum), *first); *result++ = sum; }
    return result;
}

template<class InputIt, class OutputIt>
constexpr OutputIt inclusive_scan(InputIt first, InputIt last, OutputIt result) {
    return std::inclusive_scan(first, last, result, std::plus<>{});
}
template<class InputIt, class OutputIt, class BinaryOperation, class T>
constexpr OutputIt inclusive_scan(InputIt first, InputIt last, OutputIt result, BinaryOperation op, T init) {
    for (; first != last; ++first) { init = op(std::move(init), *first); *result++ = init; }
    return result;
}
template<class InputIt, class OutputIt, class T, class BinaryOperation>
constexpr OutputIt exclusive_scan(InputIt first, InputIt last, OutputIt result, T init, BinaryOperation op) {
    for (; first != last; ++first) { auto value = *first; *result++ = init; init = op(std::move(init), value); }
    return result;
}

template<class InputIt, class OutputIt, class T>
constexpr OutputIt exclusive_scan(InputIt first, InputIt last, OutputIt result, T init) {
    return std::exclusive_scan(first, last, result, std::move(init), std::plus<>{});
}
template<class InputIt, class OutputIt, class UnaryOperation, class BinaryOperation>
constexpr OutputIt transform_inclusive_scan(InputIt first, InputIt last, OutputIt result, BinaryOperation op, UnaryOperation transform) {
    if (first == last) return result;
    auto sum = transform(*first);
    *result++ = sum;
    while (++first != last) { sum = op(std::move(sum), transform(*first)); *result++ = sum; }
    return result;
}
template<class InputIt, class OutputIt, class UnaryOperation, class BinaryOperation, class T>
constexpr OutputIt transform_inclusive_scan(InputIt first, InputIt last, OutputIt result, BinaryOperation op, UnaryOperation transform, T init) {
    for (; first != last; ++first) { init = op(std::move(init), transform(*first)); *result++ = init; }
    return result;
}
template<class InputIt, class OutputIt, class T, class BinaryOperation, class UnaryOperation>
constexpr OutputIt transform_exclusive_scan(InputIt first, InputIt last, OutputIt result, T init, BinaryOperation op, UnaryOperation transform) {
    for (; first != last; ++first) { auto value = transform(*first); *result++ = init; init = op(std::move(init), value); }
    return result;
}

} // namespace std
#endif
#endif
