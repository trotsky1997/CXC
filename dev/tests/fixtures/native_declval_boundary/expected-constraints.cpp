// SPDX-License-Identifier: Apache-2.0
#include <expected>
#include "dispatch_error.hpp"
using cxrt::DispatchFailure;using cxrt::DispatchError;
static_assert(cx::rt::native_expected_detail::alternative<std::uint64_t>::valid);
static_assert(cx::rt::native_expected_detail::alternative<DispatchError>::valid);
static_assert(__is_same(decltype(cx::rt::declval<const DispatchError&>()),const DispatchError&));
static_assert(noexcept(DispatchError(cx::rt::declval<const DispatchError&>())));
static_assert(noexcept(cx::rt::declval<DispatchError&>()=cx::rt::declval<const DispatchError&>()));
int main(){
    std::expected<std::uint64_t,DispatchError> a=std::uint64_t(42);
    std::expected<std::uint64_t,DispatchError> b=std::unexpected(DispatchError{DispatchFailure::callback_failed,7});
    if(!a||*a!=42||b||b.error().kind!=DispatchFailure::callback_failed||b.error().index!=7)return 1;
    a=b;if(a||a.error().index!=7)return 2;
    return 42;
}
