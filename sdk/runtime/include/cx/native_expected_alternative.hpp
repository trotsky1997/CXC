// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native expected alternative requires -ffreestanding"
#endif
#include <cx/type_traits_core.hpp>
#include <cx/declval_core.hpp>

// The actual selected expected's type-only alternative constraints.
// These do not prove storage, lifetime, copying ownership or runtime ABI.
namespace cx::rt::native_expected_detail {
template<class T> struct alternative {
    static_assert(!is_reference<T>::value && is_same<T,remove_cv_t<T>>::value,
                  "selected expected requires an unqualified object alternative");
    static_assert(sizeof(T)<=64 && alignof(T)<=16,
                  "selected expected alternative exceeds bounded storage");
    static_assert(__is_trivially_copyable(T),
                  "selected expected requires trivially copyable alternatives");
    static_assert(noexcept(T(cx::rt::declval<const T&>())),
                  "selected expected requires nonthrowing copy construction");
    static_assert(noexcept(cx::rt::declval<T&>()=cx::rt::declval<const T&>()),
                  "selected expected requires nonthrowing copy assignment");
    static constexpr bool valid=true;
};
} // namespace cx::rt::native_expected_detail
