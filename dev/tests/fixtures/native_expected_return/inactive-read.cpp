// SPDX-License-Identifier: Apache-2.0
#include "cxrt.hpp"
// Compile-only negative: deliberately violates the selected observer's
// active-alternative precondition; never link or execute this source.
std::uint64_t rejected(std::uint64_t count) {
    const cxrt::DispatchResult value(count);
    return value.error().index;
}
