// SPDX-License-Identifier: Apache-2.0
#pragma once
// Used only to exchange the scalar, enum and pointer state of the byte streams.
namespace cx::detail::streams {
template<class T,class U> inline T replace_value(T& slot,U replacement) noexcept {
    T previous=slot;
    slot=replacement;
    return previous;
}
template<class T> inline void swap_value(T& a,T& b) noexcept {
    T previous=a;
    a=b;
    b=previous;
}
}
