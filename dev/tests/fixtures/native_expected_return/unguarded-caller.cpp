// SPDX-License-Identifier: Apache-2.0
#include "provider.hpp"
// Compile-only negative: no active-alternative branch guard.
int rejected() {
    const auto result=s40_return_value(42ul);
    if(*result!=42ul)return 1;
    return 42;
}
