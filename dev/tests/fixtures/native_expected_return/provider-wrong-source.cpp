// SPDX-License-Identifier: Apache-2.0
#include "provider.hpp"
static std::uint64_t unrelated=19;
// Genuine selected expected/error chain, but the dynamic value is not the sole parameter.
cxrt::DispatchResult rejected_source(std::uint64_t count) {
    return std::unexpected(cxrt::DispatchError{cxrt::DispatchFailure::callback_failed,unrelated});
}
