// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/charconv_float.hpp requires the freestanding SDK"
#endif

// The public float/double charconv entry uses the same exact IEEE conversion
// implementation as native format and streams. It includes decimal, hex,
// shortest round-trip, precision and bounded-range parsing without a host CRT.
#include "decimal.hpp"
