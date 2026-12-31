// SPDX-License-Identifier: Apache-2.0
#include "provider.cpp"
static_assert(__is_same(cxrt::DispatchResult,std::expected<std::uint64_t,cxrt::DispatchError>));
