// SPDX-License-Identifier: Apache-2.0
#pragma once
#if defined(CX_NATIVE_SELECTED_OPTIONAL)
#include <cx/native_optional.hpp>
#else
#if __STDC_HOSTED__
#error "cx/optional.hpp is the freestanding owning optional; use <optional> when hosted"
#endif
#ifndef _GLIBCXX_OPTIONAL
#define _GLIBCXX_OPTIONAL 1
#endif
#undef __cpp_lib_optional
#define __cpp_lib_optional 202110L
#include <compare>
#include <initializer_list>
#include <new>
#include <type_traits>
#include <utility>
#include <bits/invoke.h>
#include <bits/stl_construct.h>
#include <bits/functional_hash.h>
namespace std {
struct nullopt_t {
    struct token {};
    explicit constexpr nullopt_t(token) noexcept {}
};
inline constexpr nullopt_t nullopt{nullopt_t::token{}};
template<class T> class optional;
}
namespace cx::detail::optional {
template<class T> inline constexpr bool is_optional = false;
template<class T> inline constexpr bool is_optional<std::optional<T>> = true;
struct invoke_tag {};
template<class T> union storage {
    unsigned char empty;
    T value;
    constexpr storage() noexcept : empty(0) {}
    template<class... A> constexpr explicit storage(std::in_place_t,A&&... a)
        : value(std::forward<A>(a)...) {}
    template<class F,class A> constexpr explicit storage(invoke_tag,F&& f,A&& a)
        : value(std::__invoke(std::forward<F>(f),std::forward<A>(a))) {}
    constexpr storage(const storage&) = default;
    constexpr storage(storage&&) = default;
    constexpr storage& operator=(const storage&) = default;
    constexpr storage& operator=(storage&&) = default;
    constexpr ~storage() requires std::is_trivially_destructible_v<T> = default;
    constexpr ~storage() requires(!std::is_trivially_destructible_v<T>) {}
};
template<class T,class U> inline constexpr bool consumes_optional =
    std::is_constructible_v<T,std::optional<U>&> ||
    std::is_constructible_v<T,const std::optional<U>&> ||
    std::is_constructible_v<T,std::optional<U>&&> ||
    std::is_constructible_v<T,const std::optional<U>&&> ||
    std::is_convertible_v<std::optional<U>&,T> ||
    std::is_convertible_v<const std::optional<U>&,T> ||
    std::is_convertible_v<std::optional<U>&&,T> ||
    std::is_convertible_v<const std::optional<U>&&,T>;
}
namespace std {
template<class T> class optional {
    static_assert(is_object_v<T> && !is_array_v<T> && is_destructible_v<T>,
                  "optional needs a destructible non-array object");
    static_assert(!is_same_v<remove_cv_t<T>,nullopt_t> && !is_same_v<remove_cv_t<T>,in_place_t>);
    template<class> friend class optional;
    cx::detail::optional::storage<T> storage_;
    bool engaged_ = false;
    constexpr void require_value() const noexcept { if(!engaged_) __builtin_trap(); }
    template<class... A> constexpr T& construct(A&&... a) {
        T* result=std::construct_at(std::addressof(storage_.value),std::forward<A>(a)...);
        engaged_=true;
        return *result;
    }
    template<class F,class A> constexpr optional(cx::detail::optional::invoke_tag tag,F&& f,A&& a)
        : storage_(tag,std::forward<F>(f),std::forward<A>(a)),engaged_(true) {}
    template<class Self,class F> static constexpr auto chain(Self&& self,F&& f) {
        using R=remove_cvref_t<invoke_result_t<F,decltype(*std::forward<Self>(self))>>;
        static_assert(cx::detail::optional::is_optional<R>,"and_then must return optional");
        if(self) return std::__invoke(std::forward<F>(f),*std::forward<Self>(self));
        return R(nullopt);
    }
    template<class Self,class F> static constexpr auto map(Self&& self,F&& f) {
        using U=remove_cv_t<invoke_result_t<F,decltype(*std::forward<Self>(self))>>;
        static_assert(is_object_v<U> && !is_array_v<U>,"transform needs a value result");
        if(self) return optional<U>(cx::detail::optional::invoke_tag{},
                                   std::forward<F>(f),*std::forward<Self>(self));
        return optional<U>(nullopt);
    }
public:
    using value_type=T;
    constexpr optional() noexcept = default;
    constexpr optional(nullopt_t) noexcept {}
    constexpr optional(const optional&) requires is_trivially_copy_constructible_v<T> = default;
    constexpr optional(const optional& other)
        requires(is_copy_constructible_v<T> && !is_trivially_copy_constructible_v<T>) {
        if(other) construct(*other);
    }
    constexpr optional(const optional&) requires(!is_copy_constructible_v<T>) = delete;
    constexpr optional(optional&&) requires is_trivially_move_constructible_v<T> = default;
    constexpr optional(optional&& other) noexcept(is_nothrow_move_constructible_v<T>)
        requires(is_move_constructible_v<T> && !is_trivially_move_constructible_v<T>) {
        if(other) construct(std::move(*other));
    }
    constexpr optional(optional&&) requires(!is_move_constructible_v<T>) = delete;
    template<class U=T>
        requires(!is_same_v<remove_cvref_t<U>,optional> &&
                 !is_same_v<remove_cvref_t<U>,in_place_t> &&
                 !is_same_v<remove_cvref_t<U>,nullopt_t> &&
                 !(is_same_v<remove_cv_t<T>,bool> && cx::detail::optional::is_optional<remove_cvref_t<U>>) &&
                 is_constructible_v<T,U>)
    constexpr explicit(!is_convertible_v<U,T>) optional(U&& value)
        noexcept(is_nothrow_constructible_v<T,U>)
        : storage_(in_place,std::forward<U>(value)),engaged_(true) {}
    template<class... A> requires is_constructible_v<T,A...>
    constexpr explicit optional(in_place_t,A&&... a)
        noexcept(is_nothrow_constructible_v<T,A...>)
        : storage_(in_place,std::forward<A>(a)...),engaged_(true) {}
    template<class U,class... A> requires is_constructible_v<T,initializer_list<U>&,A...>
    constexpr explicit optional(in_place_t,initializer_list<U> list,A&&... a)
        : storage_(in_place,list,std::forward<A>(a)...),engaged_(true) {}
    template<class U> requires(!is_same_v<T,U> && is_constructible_v<T,const U&> &&
        (is_same_v<remove_cv_t<T>,bool> || !cx::detail::optional::consumes_optional<T,U>))
    constexpr explicit(!is_convertible_v<const U&,T>) optional(const optional<U>& other) {
        if(other) construct(*other);
    }
    template<class U> requires(!is_same_v<T,U> && is_constructible_v<T,U> &&
        (is_same_v<remove_cv_t<T>,bool> || !cx::detail::optional::consumes_optional<T,U>))
    constexpr explicit(!is_convertible_v<U,T>) optional(optional<U>&& other) {
        if(other) construct(std::move(*other));
    }
    constexpr ~optional() requires is_trivially_destructible_v<T> = default;
    constexpr ~optional() requires(!is_trivially_destructible_v<T>) { reset(); }

    constexpr optional& operator=(nullopt_t) noexcept { reset(); return *this; }
    constexpr optional& operator=(const optional&)
        requires(is_trivially_copy_constructible_v<T> && is_trivially_copy_assignable_v<T> &&
                 is_trivially_destructible_v<T>) = default;
    constexpr optional& operator=(const optional& other)
        requires(is_copy_constructible_v<T> && is_copy_assignable_v<T> &&
                 !(is_trivially_copy_constructible_v<T> && is_trivially_copy_assignable_v<T> &&
                   is_trivially_destructible_v<T>)) {
        if(this!=std::addressof(other)) {
            if(other) { if(engaged_) storage_.value=*other; else construct(*other); }
            else reset();
        }
        return *this;
    }
    constexpr optional& operator=(const optional&)
        requires(!is_copy_constructible_v<T> || !is_copy_assignable_v<T>) = delete;
    constexpr optional& operator=(optional&&)
        requires(is_trivially_move_constructible_v<T> && is_trivially_move_assignable_v<T> &&
                 is_trivially_destructible_v<T>) = default;
    constexpr optional& operator=(optional&& other)
        noexcept(is_nothrow_move_constructible_v<T> && is_nothrow_move_assignable_v<T>)
        requires(is_move_constructible_v<T> && is_move_assignable_v<T> &&
                 !(is_trivially_move_constructible_v<T> && is_trivially_move_assignable_v<T> &&
                   is_trivially_destructible_v<T>)) {
        if(this!=std::addressof(other)) {
            if(other) { if(engaged_) storage_.value=std::move(*other); else construct(std::move(*other)); }
            else reset();
        }
        return *this;
    }
    constexpr optional& operator=(optional&&)
        requires(!is_move_constructible_v<T> || !is_move_assignable_v<T>) = delete;
    template<class U=T> requires(!is_same_v<remove_cvref_t<U>,optional> &&
        !is_same_v<remove_cvref_t<U>,nullopt_t> &&
        !(is_same_v<remove_cv_t<T>,bool> && cx::detail::optional::is_optional<remove_cvref_t<U>>) &&
        is_constructible_v<T,U> && is_assignable_v<T&,U>)
    constexpr optional& operator=(U&& value) {
        if(engaged_) storage_.value=std::forward<U>(value);
        else construct(std::forward<U>(value));
        return *this;
    }
    template<class U> requires(!is_same_v<T,U> && is_constructible_v<T,const U&> &&
        is_assignable_v<T&,const U&> &&
        (is_same_v<remove_cv_t<T>,bool> || !cx::detail::optional::consumes_optional<T,U>))
    constexpr optional& operator=(const optional<U>& other) {
        if(other) { if(engaged_) storage_.value=*other; else construct(*other); }
        else reset();
        return *this;
    }
    template<class U> requires(!is_same_v<T,U> && is_constructible_v<T,U> && is_assignable_v<T&,U> &&
        (is_same_v<remove_cv_t<T>,bool> || !cx::detail::optional::consumes_optional<T,U>))
    constexpr optional& operator=(optional<U>&& other) {
        if(other) { if(engaged_) storage_.value=std::move(*other); else construct(std::move(*other)); }
        else reset();
        return *this;
    }

    constexpr explicit operator bool() const noexcept { return engaged_; }
    constexpr bool has_value() const noexcept { return engaged_; }
    constexpr T* operator->() noexcept { require_value(); return std::addressof(storage_.value); }
    constexpr const T* operator->() const noexcept { require_value(); return std::addressof(storage_.value); }
    constexpr T& operator*() & noexcept { require_value(); return storage_.value; }
    constexpr const T& operator*() const& noexcept { require_value(); return storage_.value; }
    constexpr T&& operator*() && noexcept { require_value(); return std::move(storage_.value); }
    constexpr const T&& operator*() const&& noexcept { require_value(); return std::move(storage_.value); }
    // Matches the SDK no-exception container profile: missing value traps.
    constexpr T& value() & { return **this; }
    constexpr const T& value() const& { return **this; }
    constexpr T&& value() && { return *std::move(*this); }
    constexpr const T&& value() const&& { return *std::move(*this); }
    template<class U> constexpr T value_or(U&& fallback) const&
        requires(is_copy_constructible_v<T> && is_convertible_v<U,T>) {
        return engaged_ ? **this : static_cast<T>(std::forward<U>(fallback));
    }
    template<class U> constexpr T value_or(U&& fallback) &&
        requires(is_move_constructible_v<T> && is_convertible_v<U,T>) {
        return engaged_ ? *std::move(*this) : static_cast<T>(std::forward<U>(fallback));
    }
    constexpr void reset() noexcept {
        if(engaged_) { engaged_=false; std::destroy_at(std::addressof(storage_.value)); }
    }
    template<class... A> requires is_constructible_v<T,A...>
    constexpr T& emplace(A&&... a) { reset(); return construct(std::forward<A>(a)...); }
    template<class U,class... A> requires is_constructible_v<T,initializer_list<U>&,A...>
    constexpr T& emplace(initializer_list<U> list,A&&... a) { reset(); return construct(list,std::forward<A>(a)...); }
    constexpr void swap(optional& other)
        noexcept(is_nothrow_move_constructible_v<T> && is_nothrow_swappable_v<T>)
        requires(is_move_constructible_v<T> && is_swappable_v<T>) {
        if(this==std::addressof(other)) return;
        if(engaged_ && other.engaged_) { using std::swap; swap(**this,*other); }
        else if(engaged_) { other.construct(std::move(**this)); reset(); }
        else if(other.engaged_) { construct(std::move(*other)); other.reset(); }
    }
    template<class F> constexpr auto and_then(F&& f)& { return chain(*this,std::forward<F>(f)); }
    template<class F> constexpr auto and_then(F&& f)const& { return chain(*this,std::forward<F>(f)); }
    template<class F> constexpr auto and_then(F&& f)&& { return chain(std::move(*this),std::forward<F>(f)); }
    template<class F> constexpr auto and_then(F&& f)const&& { return chain(std::move(*this),std::forward<F>(f)); }
    template<class F> constexpr auto transform(F&& f)& { return map(*this,std::forward<F>(f)); }
    template<class F> constexpr auto transform(F&& f)const& { return map(*this,std::forward<F>(f)); }
    template<class F> constexpr auto transform(F&& f)&& { return map(std::move(*this),std::forward<F>(f)); }
    template<class F> constexpr auto transform(F&& f)const&& { return map(std::move(*this),std::forward<F>(f)); }
    template<class F> constexpr optional or_else(F&& f)const& requires is_copy_constructible_v<T> {
        static_assert(is_same_v<remove_cvref_t<invoke_result_t<F>>,optional>);
        return engaged_ ? *this : std::__invoke(std::forward<F>(f));
    }
    template<class F> constexpr optional or_else(F&& f)&& requires is_move_constructible_v<T> {
        static_assert(is_same_v<remove_cvref_t<invoke_result_t<F>>,optional>);
        return engaged_ ? std::move(*this) : std::__invoke(std::forward<F>(f));
    }
};
template<class T> optional(T) -> optional<T>;
template<class T> constexpr auto make_optional(T&& value) {
    return optional<decay_t<T>>(std::forward<T>(value));
}
template<class T,class... A> constexpr optional<T> make_optional(A&&... a) {
    return optional<T>(in_place,std::forward<A>(a)...);
}
template<class T,class U,class... A> constexpr optional<T> make_optional(initializer_list<U> list,A&&... a) {
    return optional<T>(in_place,list,std::forward<A>(a)...);
}
template<class T> constexpr void swap(optional<T>& a,optional<T>& b)
    noexcept(noexcept(a.swap(b))) requires requires { a.swap(b); } { a.swap(b); }
template<class T,class U> requires requires(const T& a,const U& b) { bool(a==b); }
constexpr bool operator==(const optional<T>& a,const optional<U>& b) {
    return bool(a)!=bool(b) ? false : !a || bool(*a==*b);
}
template<class T,class U> requires requires(const T& a,const U& b) { a<=>b; }
constexpr auto operator<=>(const optional<T>& a,const optional<U>& b) {
    using R=compare_three_way_result_t<T,U>;
    if(a && b) return *a<=>*b;
    return static_cast<R>(bool(a)<=>bool(b));
}
template<class T,class U> requires requires(const T& a,const U& b) { bool(a<b); }
constexpr bool operator<(const optional<T>& a,const optional<U>& b) { return b && (!a || *a<*b); }
template<class T,class U> requires requires(const T& a,const U& b) { bool(a>b); }
constexpr bool operator>(const optional<T>& a,const optional<U>& b) { return a && (!b || *a>*b); }
template<class T,class U> requires requires(const T& a,const U& b) { bool(a<=b); }
constexpr bool operator<=(const optional<T>& a,const optional<U>& b) { return !a || (b && *a<=*b); }
template<class T,class U> requires requires(const T& a,const U& b) { bool(a>=b); }
constexpr bool operator>=(const optional<T>& a,const optional<U>& b) { return !b || (a && *a>=*b); }
template<class T> constexpr bool operator==(const optional<T>& value,nullopt_t) noexcept { return !value; }
template<class T> constexpr strong_ordering operator<=>(const optional<T>& value,nullopt_t) noexcept {
    return bool(value)<=>false;
}
template<class T,class U>
    requires(!cx::detail::optional::is_optional<remove_cvref_t<U>> && !is_same_v<remove_cvref_t<U>,nullopt_t> &&
             requires(const T& a,const U& b) { bool(a==b); })
constexpr bool operator==(const optional<T>& a,const U& b) { return a && *a==b; }
template<class T,class U>
    requires(!cx::detail::optional::is_optional<remove_cvref_t<U>> && !is_same_v<remove_cvref_t<U>,nullopt_t> &&
             requires(const T& a,const U& b) { a<=>b; })
constexpr auto operator<=>(const optional<T>& a,const U& b) {
    using R=compare_three_way_result_t<T,U>;
    return a ? *a<=>b : static_cast<R>(strong_ordering::less);
}
template<class T> struct hash<optional<T>> {
    size_t operator()(const optional<T>& value) const noexcept(noexcept(hash<T>{}(*value))) {
        return value ? hash<T>{}(*value) : size_t(0x6a09e667u);
    }
};
}
#include "optional_ref.hpp"

#endif // CX_NATIVE_SELECTED_OPTIONAL
