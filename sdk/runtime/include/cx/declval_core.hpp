// SPDX-License-Identifier: Apache-2.0
#pragma once

namespace cx::rt {
// Only for an unevaluated expression with a referenceable T. No definition
// is supplied. Other standard declval cases are outside this small kernel.
template<class T> T&& declval() noexcept;

} // namespace cx::rt
