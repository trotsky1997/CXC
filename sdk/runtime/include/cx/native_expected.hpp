// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native expected requires -ffreestanding"
#endif
#include <cx/native_expected_alternative.hpp>
#include <cx/native_expected_storage.hpp>

// Explicit finite Native expected storage. Only bounded, cv-unqualified,
// trivially copyable alternatives with nonthrowing copy operations are
// admitted. The union has one live alternative; no heap or default E.
// The generated union copy operations start the corresponding active
// member's lifetime, including a value/error state transition. No generic
// nontrivial ownership, monadic functions or typed bad_expected_access.
namespace cx::rt::native_expected_detail {
template<class E> union void_storage {
    unsigned char empty;
    E error;
};
}

namespace std {
template<class E> class unexpected {
    static_assert(cx::rt::native_expected_detail::alternative<E>::valid);
    E error_;
public:
    constexpr explicit unexpected(const E& value) noexcept : error_(value) {}
    constexpr const E& error() const & noexcept { return error_; }
    constexpr E& error() & noexcept { return error_; }
};
template<class E> unexpected(E)->unexpected<E>;

template<class T,class E> class expected {
    static_assert(cx::rt::native_expected_detail::alternative<T>::valid);
    static_assert(cx::rt::native_expected_detail::alternative<E>::valid);
    cx::rt::native_expected_detail::storage<T,E> storage_;
    bool has_;
public:
    using value_type=T;
    using error_type=E;
    using unexpected_type=unexpected<E>;
    constexpr expected() noexcept requires (noexcept(T{}))
        : storage_{.value={}},has_(true) {}
    constexpr expected(const T& value) noexcept
        : storage_{.value=value},has_(true) {}
    constexpr expected(const unexpected<E>& error) noexcept
        : storage_{.error=error.error()},has_(false) {}
    constexpr expected(const expected&) noexcept=default;
    constexpr expected& operator=(const expected&) noexcept=default;
    constexpr bool has_value() const noexcept { return has_; }
    constexpr explicit operator bool() const noexcept { return has_; }
    // As in expected's unchecked observers, the selected alternative is
    // a precondition. Enforce it before any access to inactive storage.
    constexpr T& operator*() & noexcept { if(!has_)__builtin_trap(); return storage_.value; }
    constexpr const T& operator*() const & noexcept { if(!has_)__builtin_trap(); return storage_.value; }
    constexpr T* operator->() noexcept { return __builtin_addressof(**this); }
    constexpr const T* operator->() const noexcept { return __builtin_addressof(**this); }
    constexpr E& error() & noexcept { if(has_)__builtin_trap(); return storage_.error; }
    constexpr const E& error() const & noexcept { if(has_)__builtin_trap(); return storage_.error; }
    // value() deliberately absent: checked throwing access needs a
    // physically verified typed bad_expected_access provider.
};

template<class E> class expected<void,E> {
    static_assert(cx::rt::native_expected_detail::alternative<E>::valid);
    cx::rt::native_expected_detail::void_storage<E> storage_;
    bool has_;
public:
    using value_type=void;
    using error_type=E;
    using unexpected_type=unexpected<E>;
    constexpr expected() noexcept : storage_{.empty=0},has_(true) {}
    constexpr expected(const unexpected<E>& error) noexcept : storage_{.error=error.error()},has_(false) {}
    constexpr expected(const expected&) noexcept=default;
    constexpr expected& operator=(const expected&) noexcept=default;
    constexpr bool has_value() const noexcept { return has_; }
    constexpr explicit operator bool() const noexcept { return has_; }
    constexpr void operator*() const noexcept { if(!has_)__builtin_trap(); }
    constexpr E& error() & noexcept { if(has_)__builtin_trap(); return storage_.error; }
    constexpr const E& error() const & noexcept { if(has_)__builtin_trap(); return storage_.error; }
};
} // namespace std
