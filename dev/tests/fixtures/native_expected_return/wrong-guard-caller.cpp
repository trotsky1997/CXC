// SPDX-License-Identifier: Apache-2.0
#include "provider.hpp"
// Compile-only negative: value guard followed by an error read.
// Never execute this source; the actual SDK access precondition is unmet.
int rejected() {
    const auto result=s40_return_value(42ul);
    if(!result||result.error().index!=42ul)return 1;
    return 42;
}
