// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native expected requires -ffreestanding"
#endif
#include <cx/native_expected_primary.hpp>

// The full public expected surface also defines its actual void storage
// and void specialization. Primary-only consumers have the same primary
// class and a genuine incomplete declaration of this specialization.
namespace cx::rt::native_expected_detail {
template<class E> union void_storage {
    unsigned char empty;
    E error;
};
}

namespace std {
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
#if defined(__cpp_exceptions) && __has_include(<cx/native_placement_new.hpp>)
    constexpr void value() const & {
        if(!has_)throw bad_expected_access<E>(storage_.error);
    }
    constexpr void value() && {
        if(!has_)throw bad_expected_access<E>(static_cast<E&&>(storage_.error));
    }
#endif
    constexpr void operator*() const noexcept { if(!has_)__builtin_trap(); }
    constexpr E& error() & noexcept { if(has_)__builtin_trap(); return storage_.error; }
    constexpr const E& error() const & noexcept { if(has_)__builtin_trap(); return storage_.error; }
};
} // namespace std
