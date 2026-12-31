// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native unexpected requires -ffreestanding"
#endif
#include <cx/native_expected_alternative.hpp>

// The actual selected expected error owner and its deduction guide.
// This is not a separate compatibility class or runtime lifetime proof.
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

} // namespace std
