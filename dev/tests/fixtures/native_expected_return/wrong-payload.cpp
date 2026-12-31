// SPDX-License-Identifier: Apache-2.0
#include "cxrt.hpp"
cxrt::DispatchResult rejected(std::uint64_t index) {
    return std::unexpected(index);
}
