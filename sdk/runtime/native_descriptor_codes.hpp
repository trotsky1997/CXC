// SPDX-License-Identifier: Apache-2.0
#pragma once
namespace cxc_native_descriptor {
// Linux raw descriptor status values have signed int identity, not storage.
constexpr int interrupted() noexcept { return -4; }
constexpr int invalid() noexcept { return -22; }
}
