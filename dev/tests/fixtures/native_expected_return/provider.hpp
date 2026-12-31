// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "cxrt.hpp"

cxrt::DispatchResult s40_return_invalid(std::uint64_t count);
cxrt::DispatchResult s40_return_callback(std::uint64_t index);
cxrt::DispatchResult s40_return_value(std::uint64_t count);
