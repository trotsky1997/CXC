// SPDX-License-Identifier: Apache-2.0
#include <cx/native_unexpected.hpp>
#include "dispatch_error.hpp"
using Error=cxrt::DispatchError;
using Failure=cxrt::DispatchFailure;
extern const bool& later;
int main(){
    Error input{Failure::callback_failed,18446744073709551557ul};
    const auto result=std::unexpected(input);
    if(result.error().kind!=Failure::callback_failed)return 1;
    if(result.error().index!=18446744073709551557ul)return 2;
    if(!later)return 3;
    return 42;
}
const bool& later=cx::rt::native_expected_detail::alternative<Error>::valid;
