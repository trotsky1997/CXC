// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/utility_core.hpp>

// Elementary, direct, ordinary Native functional building blocks. These
// are not the full standard <functional> interface, member-pointer
// invocation, pointer total ordering, or an owning callback abstraction.
namespace cx::rt {

template<class T = void> struct less {
    constexpr bool operator()(const T& left, const T& right) const {
        return left < right;
    }
};

template<> struct less<void> {
    using is_transparent = void;
    template<class Left, class Right>
    constexpr auto operator()(Left&& left, Right&& right) const
        -> decltype(cx::rt::forward<Left>(left) < cx::rt::forward<Right>(right)) {
        return cx::rt::forward<Left>(left) < cx::rt::forward<Right>(right);
    }
};

template<class T = void> struct equal_to {
    constexpr bool operator()(const T& left, const T& right) const {
        return left == right;
    }
};

template<> struct equal_to<void> {
    using is_transparent = void;
    template<class Left, class Right>
    constexpr auto operator()(Left&& left, Right&& right) const
        -> decltype(cx::rt::forward<Left>(left) == cx::rt::forward<Right>(right)) {
        return cx::rt::forward<Left>(left) == cx::rt::forward<Right>(right);
    }
};

// Direct invocation of a callable expression, preserving argument and
// result categories. Member pointers are deliberately outside this core.
template<class F, class... Args>
constexpr auto invoke(F&& target, Args&&... args)
    -> decltype(cx::rt::forward<F>(target)(cx::rt::forward<Args>(args)...)) {
    return cx::rt::forward<F>(target)(cx::rt::forward<Args>(args)...);
}

// A non-owning lvalue reference. No allocation, lifetime extension,
// implicit ownership, or null/default construction is provided.
template<class T> class reference_wrapper {
    T* object_;
public:
    using type = T;
    constexpr reference_wrapper(T& object) noexcept : object_(__builtin_addressof(object)) {}
    reference_wrapper(T&&) = delete;
    constexpr T& get() const noexcept { return *object_; }
    constexpr operator T&() const noexcept { return get(); }

    template<class... Args>
    constexpr auto operator()(Args&&... args) const
        -> decltype(cx::rt::invoke(cx::rt::declval<T&>(), cx::rt::forward<Args>(args)...)) {
        return cx::rt::invoke(get(), cx::rt::forward<Args>(args)...);
    }
};

template<class T>
constexpr reference_wrapper<T> ref(T& value) noexcept {
    return reference_wrapper<T>(value);
}
template<class T> void ref(const T&&) = delete;

template<class T>
constexpr reference_wrapper<const T> cref(const T& value) noexcept {
    return reference_wrapper<const T>(value);
}
template<class T> void cref(const T&&) = delete;

} // namespace cx::rt
