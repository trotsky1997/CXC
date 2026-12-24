// SPDX-License-Identifier: Apache-2.0
#pragma once

// IEEE binary32/binary64, nearest-even. No dynamic fenv or correct-rounding claim.
extern "C" double expm1(double value) noexcept;
extern "C" float expm1f(float value) noexcept;
extern "C" double log1p(double value) noexcept;
extern "C" float log1pf(float value) noexcept;
