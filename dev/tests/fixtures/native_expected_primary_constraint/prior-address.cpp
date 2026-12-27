// SPDX-License-Identifier: Apache-2.0
#include <cx/native_expected_alternative.hpp>
#include "dispatch_error.hpp"
// Real address demand precedes even the actual production alias declaration.
const bool* const prior_storage=&cx::rt::native_expected_detail::alternative<cxrt::DispatchError>::valid;
#include "cxrt.hpp"
int main() {
    cxrt::DispatchResult result(42ul);
    const cxrt::DispatchError error{cxrt::DispatchFailure::callback_failed,18446744073709551557ul};
    const auto rejected=std::unexpected(error);
    if(!result || rejected.error().kind!=cxrt::DispatchFailure::callback_failed)return 1;
    if(rejected.error().index!=18446744073709551557ul)return 2;
    return *prior_storage?42:3;
}
