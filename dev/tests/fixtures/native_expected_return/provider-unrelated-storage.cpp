// SPDX-License-Identifier: Apache-2.0
#include "provider.hpp"
static_assert(__is_same(cxrt::DispatchResult,std::expected<std::uint64_t,cxrt::DispatchError>));
extern "C" const unsigned long s40_expected_return_layout[6]={
    sizeof(cxrt::DispatchResult),alignof(cxrt::DispatchResult),
    sizeof(std::unexpected<cxrt::DispatchError>),alignof(std::unexpected<cxrt::DispatchError>),
    sizeof(cxrt::DispatchError),alignof(cxrt::DispatchError)
};
// Actual production return expressions, with the same dynamic input type.
cxrt::DispatchResult s40_return_invalid(std::uint64_t count) {
    return std::unexpected(cxrt::DispatchError{cxrt::DispatchFailure::invalid_action,count});
}
cxrt::DispatchResult s40_return_callback(std::uint64_t index) {
    return std::unexpected(cxrt::DispatchError{cxrt::DispatchFailure::callback_failed,index});
}
cxrt::DispatchResult s40_return_value(std::uint64_t count) {
    return count;
}

// Same written shape, but not the actual selected result storage primary.
template<class T,class E> union UnrelatedStorage { T value; E error; };
