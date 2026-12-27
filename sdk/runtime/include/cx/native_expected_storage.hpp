// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "selected Native expected storage requires -ffreestanding"
#endif

// Actual mixed and same-type expected aggregate storage. A designated
// initializer selects the active alternative; no independent tag,
// constructor dispatch, owning wrapper, or runtime lifetime proof here.
namespace cx::rt::native_expected_detail {
template<class T,class E> union storage {
    T value;
    E error;
};
} // namespace cx::rt::native_expected_detail
