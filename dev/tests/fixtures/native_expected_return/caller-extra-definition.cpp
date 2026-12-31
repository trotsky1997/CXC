// SPDX-License-Identifier: Apache-2.0
#include "provider.hpp"
int main() {
    const auto value=s40_return_value(9223372036854775850ul);
    if(!value||*value!=9223372036854775850ul)return 1;
    const auto empty=s40_return_value(0ul);
    if(!empty||*empty!=0ul)return 2;
    const auto invalid=s40_return_invalid(18446744073709551615ul);
    if(invalid||invalid.error().kind!=cxrt::DispatchFailure::invalid_action||
       invalid.error().index!=18446744073709551615ul)return 3;
    const auto callback=s40_return_callback(18446744073709551557ul);
    if(callback||callback.error().kind!=cxrt::DispatchFailure::callback_failed||
       callback.error().index!=18446744073709551557ul)return 4;
    return 42;
}

int additional_caller_definition() { return 1; }
