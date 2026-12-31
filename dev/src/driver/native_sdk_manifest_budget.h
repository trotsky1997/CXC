// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cstddef>

namespace driver {
// The self-hosting profile includes streams, charconv, selected containers,
// worker and platform headers. Bound the manifest separately. Component,
// path, header and archive validation use their own unchanged limits.
inline constexpr std::size_t kNativeSdkManifestLimit = 32 * 1024;
}
