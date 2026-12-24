// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/optional_ref.hpp is freestanding. Use <optional> in hosted programs."
#endif
#include <optional>
#include <exception>

namespace std {
// Borrowed reference specialization used by C++26 bounded-container results.
// Rebinding never assigns to or destroys the referent. Temporaries cannot bind.
template<class T> class optional<T&> {
    static_assert(is_object_v<T> && !is_array_v<T>, "optional reference needs a non-array object");
    T* pointer_ = nullptr;
    constexpr void require_value() const noexcept { if (!pointer_) std::terminate(); }
public:
    using value_type = T;
    constexpr optional() noexcept = default;
    constexpr optional(nullopt_t) noexcept {}
    constexpr optional(const optional&) noexcept = default;
    constexpr optional(optional&&) noexcept = default;
    constexpr optional& operator=(const optional&) noexcept = default;
    constexpr optional& operator=(optional&&) noexcept = default;
    template<class U> requires is_convertible_v<U*, T*>
    constexpr optional(U& value) noexcept : pointer_(std::addressof(value)) {}
    template<class U> requires is_convertible_v<U*, T*>
    constexpr explicit optional(in_place_t, U& value) noexcept : pointer_(std::addressof(value)) {}
    template<class U> requires is_convertible_v<U*, T*>
    constexpr optional(const optional<U&>& other) noexcept : pointer_(other ? std::addressof(*other) : nullptr) {}
    constexpr optional& operator=(nullopt_t) noexcept { reset(); return *this; }
    template<class U> requires is_convertible_v<U*, T*>
    constexpr optional& operator=(U& value) noexcept { pointer_ = std::addressof(value); return *this; }
    template<class U> requires is_convertible_v<U*, T*>
    constexpr optional& operator=(const optional<U&>& other) noexcept {
        pointer_ = other ? std::addressof(*other) : nullptr; return *this;
    }
    constexpr explicit operator bool() const noexcept { return pointer_ != nullptr; }
    constexpr bool has_value() const noexcept { return pointer_ != nullptr; }
    constexpr T& operator*() const noexcept { require_value(); return *pointer_; }
    constexpr T* operator->() const noexcept { require_value(); return pointer_; }
    constexpr T& value() const { return **this; }
    constexpr void reset() noexcept { pointer_ = nullptr; }
    template<class U> requires is_convertible_v<U*, T*>
    constexpr T& emplace(U& value) noexcept { pointer_ = std::addressof(value); return *pointer_; }
    constexpr void swap(optional& other) noexcept { std::swap(pointer_, other.pointer_); }
    template<class F> constexpr auto and_then(F&& function) const {
        using R = remove_cvref_t<invoke_result_t<F, T&>>;
        static_assert(cx::detail::optional::is_optional<R>, "optional::and_then returns an optional");
        if (pointer_) return std::__invoke(std::forward<F>(function), *pointer_);
        return R{};
    }
    template<class F> constexpr auto transform(F&& function) const {
        using R = remove_cv_t<invoke_result_t<F, T&>>;
        if (pointer_) return optional<R>(in_place, std::__invoke(std::forward<F>(function), *pointer_));
        return optional<R>{};
    }
    template<class F> constexpr optional or_else(F&& function) const {
        static_assert(is_same_v<remove_cvref_t<invoke_result_t<F>>, optional>);
        return pointer_ ? *this : std::__invoke(std::forward<F>(function));
    }
};
}
