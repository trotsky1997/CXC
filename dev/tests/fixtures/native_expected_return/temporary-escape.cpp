// SPDX-License-Identifier: Apache-2.0
#include "cxrt.hpp"
// Compile-only negative: a reference must not outlive the temporary.
const cxrt::DispatchError& rejected(std::uint64_t index) {
    return std::unexpected(cxrt::DispatchError{cxrt::DispatchFailure::callback_failed,index}).error();
}
