// SPDX-License-Identifier: Apache-2.0
#include <cx/native_expected_storage.hpp>
#include "dispatch_error.hpp"
using Mixed=cx::rt::native_expected_detail::storage<std::uint64_t,cxrt::DispatchError>;
int main(){ Mixed error{.error={cxrt::DispatchFailure::callback_failed,23ul}}; if(error.value==23ul)return 42;return 1; }
