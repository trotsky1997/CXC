// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native expected requires -ffreestanding"
#endif
#include <cx/native_expected_alternative.hpp>
#include <cx/native_expected_storage.hpp>
#include <cx/native_unexpected.hpp>

// The selected exception runtime owns the typed error payload for both
// storage forms. Standalone and no-exception consumers keep the original
// unchecked observers and do not acquire the exception ABI.
#if defined(__cpp_exceptions) && __has_include(<cx/native_placement_new.hpp>)
#include <cx/native_exception_base.hpp>
namespace std {
template<class E> class bad_expected_access;
template<> class bad_expected_access<void> : public exception {
protected:
    bad_expected_access() noexcept=default;
    bad_expected_access(const bad_expected_access&) noexcept=default;
    bad_expected_access(bad_expected_access&&) noexcept=default;
    bad_expected_access& operator=(const bad_expected_access&) noexcept=default;
    bad_expected_access& operator=(bad_expected_access&&) noexcept=default;
    ~bad_expected_access() override=default;
public:
    const char* what() const noexcept override { return "bad expected access"; }
};
template<class E> class bad_expected_access : public bad_expected_access<void> {
    E error_;
public:
    explicit bad_expected_access(E error) : error_(static_cast<E&&>(error)) {}
    E& error() & noexcept {return error_;}
    const E& error() const & noexcept {return error_;}
    E&& error() && noexcept {return static_cast<E&&>(error_);}
    const E&& error() const && noexcept {return static_cast<const E&&>(error_);}
};
}
#endif

// Explicit finite Native expected storage. Only bounded, cv-unqualified,
// trivially copyable alternatives with nonthrowing copy operations are
// admitted. The union has one live alternative; no heap or default E.
// The generated union copy operations start the corresponding active
// member's lifetime, including a value/error state transition. No generic
// nontrivial ownership or monadic functions.
namespace std {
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
#if defined(__cpp_exceptions) && __has_include(<cx/native_placement_new.hpp>)
    constexpr T& value() & {
        if(!has_)throw bad_expected_access<E>(storage_.error);
        return storage_.value;
    }
    constexpr const T& value() const & {
        if(!has_)throw bad_expected_access<E>(storage_.error);
        return storage_.value;
    }
    constexpr T&& value() && {
        if(!has_)throw bad_expected_access<E>(static_cast<E&&>(storage_.error));
        return static_cast<T&&>(storage_.value);
    }
    constexpr const T&& value() const && {
        if(!has_)throw bad_expected_access<E>(static_cast<const E&&>(storage_.error));
        return static_cast<const T&&>(storage_.value);
    }
#endif
};

// The full public <expected> header completes this specialization.
// A primary-only consumer must not instantiate the nonvoid primary for void.
template<class E> class expected<void,E>;
} // namespace std
