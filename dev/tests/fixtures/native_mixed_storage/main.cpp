// SPDX-License-Identifier: Apache-2.0
#include <cx/native_expected_storage.hpp>
#include "dispatch_error.hpp"
using Mixed=cx::rt::native_expected_detail::storage<std::uint64_t,cxrt::DispatchError>;
// Actual production type, not a mirror union. Both alternatives get a
// distinct lexical owner; no transition, copy, reference or escape.
int main(){
    Mixed value{.value=9223372036854775850ul};
    Mixed error{.error={cxrt::DispatchFailure::callback_failed,18446744073709551557ul}};
    if(value.value!=9223372036854775850ul)return 1;
    if(error.error.kind!=cxrt::DispatchFailure::callback_failed)return 2;
    if(error.error.index!=18446744073709551557ul)return 3;
    return 42;
}
