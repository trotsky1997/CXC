// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/any.hpp is the freestanding owning any; use <any> when hosted"
#endif
#ifndef _GLIBCXX_ANY
#define _GLIBCXX_ANY 1
#endif
#undef __cpp_lib_any
#define __cpp_lib_any 201606L
#include <new>
#include <exception>
#include <initializer_list>
#include <type_traits>
#include <utility>
#if defined(__cpp_rtti)
#include <typeinfo>
#endif

namespace std {
class any;
class bad_any_cast : public exception {
public:
    const char* what() const noexcept override { return "bad any cast"; }
};
}

namespace cx::detail::any {
template<class T> inline constexpr unsigned char type_token = 0;
template<class T> inline constexpr bool is_any = false;
template<> inline constexpr bool is_any<std::any> = true;

[[noreturn]] inline void bad_cast() {
#if defined(__cpp_exceptions)
    throw std::bad_any_cast{};
#else
    std::terminate();
#endif
}
}

namespace std {
class any {
    struct operations {
        void* (*clone)(const void*);
        void (*destroy)(void*) noexcept;
        const void* token;
#if defined(__cpp_rtti)
        const type_info& (*type)() noexcept;
#endif
    };
    void* object_ = nullptr;
    const operations* operations_ = nullptr;

    template<class T> static void* clone_object(const void* p) {
        return new T(*static_cast<const T*>(p));
    }
    template<class T> static void destroy_object(void* p) noexcept { delete static_cast<T*>(p); }
#if defined(__cpp_rtti)
    template<class T> static const type_info& object_type() noexcept { return typeid(T); }
#endif
    template<class T> static const operations* table() noexcept {
        static const operations value{
            &clone_object<T>, &destroy_object<T>, &cx::detail::any::type_token<T>
#if defined(__cpp_rtti)
            , &object_type<T>
#endif
        };
        return &value;
    }
    void clear() noexcept {
        auto* p = object_;
        auto* ops = operations_;
        object_ = nullptr;
        operations_ = nullptr;
        if (ops) ops->destroy(p);
    }
    template<class T, class... A> void construct(A&&... a) {
        T* p = new T(std::forward<A>(a)...);
        object_ = p;
        operations_ = table<T>();
    }

public:
    any() noexcept = default;
    any(const any& other) {
        if (other.operations_) {
            object_ = other.operations_->clone(other.object_);
            operations_ = other.operations_;
        }
    }
    any(any&& other) noexcept
        : object_(exchange(other.object_, nullptr)), operations_(exchange(other.operations_, nullptr)) {}
    template<class T, class D = decay_t<T>>
        requires(!cx::detail::any::is_any<D> && is_copy_constructible_v<D> &&
                 is_constructible_v<D, T> && is_destructible_v<D>)
    any(T&& value) { construct<D>(forward<T>(value)); }
    template<class T, class... A>
        requires(is_copy_constructible_v<decay_t<T>> &&
                 is_constructible_v<decay_t<T>, A...> && is_destructible_v<decay_t<T>>)
    explicit any(in_place_type_t<T>, A&&... a) { construct<decay_t<T>>(forward<A>(a)...); }
    template<class T, class U, class... A>
        requires(is_copy_constructible_v<decay_t<T>> &&
                 is_constructible_v<decay_t<T>, initializer_list<U>&, A...> && is_destructible_v<decay_t<T>>)
    explicit any(in_place_type_t<T>, initializer_list<U> list, A&&... a) {
        construct<decay_t<T>>(list, forward<A>(a)...);
    }
    ~any() { clear(); }
    any& operator=(const any& other) {
        if (this != addressof(other)) { any temporary(other); swap(temporary); }
        return *this;
    }
    any& operator=(any&& other) noexcept {
        if (this != addressof(other)) { clear(); object_ = exchange(other.object_, nullptr); operations_ = exchange(other.operations_, nullptr); }
        return *this;
    }
    template<class T, class D = decay_t<T>>
        requires(!cx::detail::any::is_any<D> && is_copy_constructible_v<D> &&
                 is_constructible_v<D, T> && is_destructible_v<D>)
    any& operator=(T&& value) { any temporary(forward<T>(value)); swap(temporary); return *this; }

    void reset() noexcept { clear(); }
    void swap(any& other) noexcept {
        auto* p = object_; object_ = other.object_; other.object_ = p;
        auto* ops = operations_; operations_ = other.operations_; other.operations_ = ops;
    }
    bool has_value() const noexcept { return operations_ != nullptr; }
    explicit operator bool() const noexcept { return has_value(); }
#if defined(__cpp_rtti)
    const type_info& type() const noexcept { return operations_ ? operations_->type() : typeid(void); }
#endif
    template<class T, class... A>
        requires(is_copy_constructible_v<decay_t<T>> &&
                 is_constructible_v<decay_t<T>, A...> && is_destructible_v<decay_t<T>>)
    decay_t<T>& emplace(A&&... a) {
        reset();
        construct<decay_t<T>>(forward<A>(a)...);
        return *static_cast<decay_t<T>*>(object_);
    }
    template<class T, class U, class... A>
        requires(is_copy_constructible_v<decay_t<T>> &&
                 is_constructible_v<decay_t<T>, initializer_list<U>&, A...> && is_destructible_v<decay_t<T>>)
    decay_t<T>& emplace(initializer_list<U> list, A&&... a) {
        reset();
        construct<decay_t<T>>(list, forward<A>(a)...);
        return *static_cast<decay_t<T>*>(object_);
    }

    template<class T> friend T* any_cast(any*) noexcept;
    template<class T> friend const T* any_cast(const any*) noexcept;
};

template<class T>
T* any_cast(any* operand) noexcept {
    using U = remove_cv_t<T>;
    if constexpr (!is_object_v<U> || is_array_v<U>) return nullptr;
    else return operand && operand->operations_ &&
        operand->operations_->token == &cx::detail::any::type_token<U>
        ? static_cast<T*>(operand->object_) : nullptr;
}
template<class T>
const T* any_cast(const any* operand) noexcept {
    using U = remove_cv_t<T>;
    if constexpr (!is_object_v<U> || is_array_v<U>) return nullptr;
    else return operand && operand->operations_ &&
        operand->operations_->token == &cx::detail::any::type_token<U>
        ? static_cast<const T*>(operand->object_) : nullptr;
}
template<class T> T any_cast(any& operand) {
    using U = remove_cvref_t<T>;
    static_assert(is_constructible_v<T, U&>, "any_cast result must be constructible from the stored lvalue");
    auto* p = any_cast<U>(addressof(operand));
    if (!p) cx::detail::any::bad_cast();
    if constexpr (is_reference_v<T>) return static_cast<T>(*p);
    else return T(*p);
}
template<class T> T any_cast(const any& operand) {
    using U = remove_cvref_t<T>;
    static_assert(is_constructible_v<T, const U&>, "any_cast result must be constructible from the stored const lvalue");
    auto* p = any_cast<U>(addressof(operand));
    if (!p) cx::detail::any::bad_cast();
    if constexpr (is_reference_v<T>) return static_cast<T>(*p);
    else return T(*p);
}
template<class T> T any_cast(any&& operand) {
    using U = remove_cvref_t<T>;
    static_assert(is_constructible_v<T, U>, "any_cast result must be constructible from the stored rvalue");
    auto* p = any_cast<U>(addressof(operand));
    if (!p) cx::detail::any::bad_cast();
    return static_cast<T>(move(*p));
}
template<class T, class... A>
    requires(is_copy_constructible_v<decay_t<T>> && is_constructible_v<decay_t<T>, A...>)
any make_any(A&&... a) { return any(in_place_type<T>, forward<A>(a)...); }
template<class T, class U, class... A>
    requires(is_copy_constructible_v<decay_t<T>> &&
             is_constructible_v<decay_t<T>, initializer_list<U>&, A...>)
any make_any(initializer_list<U> list, A&&... a) { return any(in_place_type<T>, list, forward<A>(a)...); }
inline void swap(any& a, any& b) noexcept { a.swap(b); }
}
