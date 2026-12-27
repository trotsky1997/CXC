// SPDX-License-Identifier: Apache-2.0
#include "cxrt.hpp"
// Compile-only negative for the structural observation. This is NOT
// an alternate implementation of the actual production DispatchResult.
namespace negative {
template<class T,class E> class Result {
    static_assert(cx::rt::native_expected_detail::alternative<T>::valid);
    static_assert(cx::rt::native_expected_detail::alternative<E>::valid);
    cx::rt::native_expected_detail::storage<T,E> storage_;
    bool has_;
public:
    constexpr Result(const T& value) noexcept : storage_{.value=value},has_(true) { has_=false; }
};
}
negative::Result<std::uint64_t,cxrt::DispatchError> rejected(std::uint64_t count) {
    return count;
}
