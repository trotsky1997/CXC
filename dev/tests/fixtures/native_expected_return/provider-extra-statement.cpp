// SPDX-License-Identifier: Apache-2.0
#include "provider.hpp"
// The genuine selected constructor still matches; whole lexical source does not.
cxrt::DispatchResult rejected_extra(std::uint64_t count) {
    ++count;
    return std::unexpected(cxrt::DispatchError{cxrt::DispatchFailure::invalid_action,count});
}
