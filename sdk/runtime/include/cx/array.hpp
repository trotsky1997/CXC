// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/array.hpp is the freestanding owning array; use <array> when hosted"
#endif
#ifndef _GLIBCXX_ARRAY
#define _GLIBCXX_ARRAY 1
#endif
#include <cstddef>
#ifdef CX_NATIVE_SELECTED_ARRAY
#include <cx/same_type_patterns.hpp>
#include <type_traits>
#include <utility>
#else
#include <compare>
#include <iterator>
#include <type_traits>
#include <utility>
#endif
namespace cx::detail::fixed_array {
template<class T, std::size_t N> struct storage { using type = T[N]; };
template<class T> struct storage<T, 0> { using type = unsigned char; };
#ifndef CX_NATIVE_SELECTED_ARRAY
template<class T, class U> constexpr auto compare(const T& a, const U& b) {
    if constexpr (requires { a <=> b; }) return a <=> b;
    else {
        if (a < b) return std::weak_ordering::less;
        if (b < a) return std::weak_ordering::greater;
        return std::weak_ordering::equivalent;
    }
}
#endif
}
namespace std {
template<class T, size_t N> struct array {
    using value_type = T;
    using size_type = size_t;
    using difference_type = ptrdiff_t;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;
    using iterator = T*;
    using const_iterator = const T*;
#ifndef CX_NATIVE_SELECTED_ARRAY
    using reverse_iterator = std::reverse_iterator<iterator>;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;
#endif
    // Public storage keeps aggregate initialization and automatic element
    // lifetime. N==0 constructs no T and imposes no T default constructor.
    typename cx::detail::fixed_array::storage<T,N>::type storage_;

    constexpr pointer data() noexcept {
        if constexpr (N) return storage_;
        else return nullptr;
    }
    constexpr const_pointer data() const noexcept {
        if constexpr (N) return storage_;
        else return nullptr;
    }
    constexpr iterator begin() noexcept { return data(); }
    constexpr const_iterator begin() const noexcept { return data(); }
    constexpr const_iterator cbegin() const noexcept { return data(); }
    constexpr iterator end() noexcept { if constexpr (N) return data()+N; else return data(); }
    constexpr const_iterator end() const noexcept { if constexpr (N) return data()+N; else return data(); }
    constexpr const_iterator cend() const noexcept { return end(); }
#ifndef CX_NATIVE_SELECTED_ARRAY
    constexpr reverse_iterator rbegin() noexcept { return reverse_iterator(end()); }
    constexpr const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }
    constexpr const_reverse_iterator crbegin() const noexcept { return const_reverse_iterator(end()); }
    constexpr reverse_iterator rend() noexcept { return reverse_iterator(begin()); }
    constexpr const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }
    constexpr const_reverse_iterator crend() const noexcept { return const_reverse_iterator(begin()); }
#endif
    [[nodiscard]] constexpr bool empty() const noexcept { return N == 0; }
    constexpr size_type size() const noexcept { return N; }
    constexpr size_type max_size() const noexcept { return N; }
    constexpr reference operator[](size_type index) noexcept {
        if (index >= N) __builtin_trap();
        return data()[index];
    }
    constexpr const_reference operator[](size_type index) const noexcept {
        if (index >= N) __builtin_trap();
        return data()[index];
    }
#if defined(CX_NATIVE_SELECTED_ARRAY_AT)
    constexpr reference at(size_type index) {
        if(index>=N)throw out_of_range("array::at index exceeds size");
        return data()[index];
    }
    constexpr const_reference at(size_type index) const {
        if(index>=N)throw out_of_range("array::at index exceeds size");
        return data()[index];
    }
#elif !defined(CX_NATIVE_SELECTED_ARRAY)
    // This no-exception runtime traps rather than throwing out_of_range.
    constexpr reference at(size_type index) { return (*this)[index]; }
    constexpr const_reference at(size_type index) const { return (*this)[index]; }
#endif
    constexpr reference front() noexcept { return (*this)[0]; }
    constexpr const_reference front() const noexcept { return (*this)[0]; }
    constexpr reference back() noexcept { return (*this)[N ? N-1 : 0]; }
    constexpr const_reference back() const noexcept { return (*this)[N ? N-1 : 0]; }
    constexpr void fill(const T& value) {
        if constexpr (N) for (size_type i=0;i<N;++i) data()[i]=value;
    }
#ifndef CX_NATIVE_SELECTED_ARRAY
    constexpr void swap(array& other) noexcept(N == 0 || is_nothrow_swappable_v<T>)
        requires(N == 0 || is_swappable_v<T>) {
        if constexpr (N) for (size_type i=0;i<N;++i) {
            using std::swap;
            swap(data()[i],other.data()[i]);
        }
    }
#endif
};
template<class T,size_t N> constexpr bool operator==(const array<T,N>& a,const array<T,N>& b) {
    if constexpr (N) for(size_t i=0;i<N;++i) if(!(a[i]==b[i])) return false;
    return true;
}
#ifdef CX_NATIVE_SELECTED_ARRAY
template<class T, class... U> requires ((cx::rt::is_same<T,U>::value) && ...)
array(T,U...) -> array<T,1+sizeof...(U)>;
// Integral coordinates have a total value order. Compare in index order,
// including the empty range, never by byte order or storage address.
template<class T,size_t N> requires (__is_integral(T))
constexpr bool operator<(const array<T,N>& a,const array<T,N>& b) {
    for(size_t i=0;i<N;++i) {
        if(a[i]<b[i])return true;
        if(b[i]<a[i])return false;
    }
    return false;
}
template<class T,size_t N> requires (__is_integral(T))
constexpr bool operator>(const array<T,N>& a,const array<T,N>& b) {return b<a;}
template<class T,size_t N> requires (__is_integral(T))
constexpr bool operator<=(const array<T,N>& a,const array<T,N>& b) {return !(b<a);}
template<class T,size_t N> requires (__is_integral(T))
constexpr bool operator>=(const array<T,N>& a,const array<T,N>& b) {return !(a<b);}
template<class T> struct tuple_size;
template<size_t I,class T> struct tuple_element;
#else
template<class T, class... U> requires((is_same_v<T,U>) && ...)
array(T,U...) -> array<T,1+sizeof...(U)>;
template<class T,size_t N> constexpr void swap(array<T,N>& a,array<T,N>& b)
    noexcept(noexcept(a.swap(b))) requires requires { a.swap(b); } { a.swap(b); }
template<class T,size_t N> constexpr auto operator<=>(const array<T,N>& a,const array<T,N>& b) {
    using R=decltype(cx::detail::fixed_array::compare(declval<const T&>(),declval<const T&>()));
    for(size_t i=0;i<N;++i) {
        const R order=cx::detail::fixed_array::compare(a[i],b[i]);
        if(order!=0) return order;
    }
    return R::equivalent;
}
template<class T> struct __is_tuple_like_impl;
template<class T,size_t N> struct __is_tuple_like_impl<array<T,N>> : true_type {};
#endif
template<class T,size_t N> struct tuple_size<array<T,N>> : integral_constant<size_t,N> {};
template<size_t I,class T,size_t N> struct tuple_element<I,array<T,N>> {
    static_assert(I<N,"array tuple index outside extent");
    using type=T;
};
template<size_t I,class T,size_t N> constexpr T& get(array<T,N>& a) noexcept {
    static_assert(I<N,"array get index outside extent"); return a[I];
}
template<size_t I,class T,size_t N> constexpr const T& get(const array<T,N>& a) noexcept {
    static_assert(I<N,"array get index outside extent"); return a[I];
}
template<size_t I,class T,size_t N> constexpr T&& get(array<T,N>&& a) noexcept {
    return std::move(std::get<I>(a));
}
template<size_t I,class T,size_t N> constexpr const T&& get(const array<T,N>&& a) noexcept {
    return std::move(std::get<I>(a));
}
namespace __cx_array {
template<class T,size_t N,size_t...I> constexpr auto copy(T(&a)[N],index_sequence<I...>) {
    return array<remove_cv_t<T>,N>{{a[I]...}};
}
template<class T,size_t N,size_t...I> constexpr auto move(T(&a)[N],index_sequence<I...>) {
    return array<remove_cv_t<T>,N>{{std::move(a[I])...}};
}
}
template<class T,size_t N> requires(!is_array_v<T> && is_constructible_v<remove_cv_t<T>,T&>)
constexpr auto to_array(T(&a)[N]) { return __cx_array::copy(a,make_index_sequence<N>{}); }
template<class T,size_t N> requires(!is_array_v<T> && is_constructible_v<remove_cv_t<T>,T&&>)
constexpr auto to_array(T(&&a)[N]) { return __cx_array::move(a,make_index_sequence<N>{}); }
}
