// SPDX-License-Identifier: Apache-2.0
#include "cxrt.hpp"
extern const bool& retained;
int main() {
    cxrt::DispatchResult result(42ul);
    const cxrt::DispatchError error{cxrt::DispatchFailure::callback_failed,18446744073709551557ul};
    const auto rejected=std::unexpected(error);
    if(!result || rejected.error().kind!=cxrt::DispatchFailure::callback_failed)return 1;
    if(rejected.error().index!=18446744073709551557ul)return 2;
    return retained?42:3;
}
const bool& retained=cx::rt::native_expected_detail::alternative<cxrt::DispatchError>::valid;
