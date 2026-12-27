// SPDX-License-Identifier: Apache-2.0
#include "provider.hpp"
// Genuine source-lowered result with a call across which the original
// hidden destination must survive. The independent caller supplies this
// ordinary SysV function, which deliberately clobbers caller-saved RDI.
extern "C" std::uint64_t s40_echo_clobber(std::uint64_t) noexcept;
cxrt::DispatchResult s40_echo_branch(std::uint64_t input) {
    const std::uint64_t value=s40_echo_clobber(input);
    if(value==0ul)
        return std::unexpected(cxrt::DispatchError{cxrt::DispatchFailure::callback_failed,value});
    return value;
}
