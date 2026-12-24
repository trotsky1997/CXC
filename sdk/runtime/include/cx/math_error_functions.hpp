// SPDX-License-Identifier: Apache-2.0
#pragma once

// IEEE binary32/binary64, nearest-even rounding. No dynamic fenv support.
// The approximation targets relative error below 3e-12 for double and
// 3e-6 for float on normal results. Subnormal results are subject to
// rounding and approximation error; correct rounding is not guaranteed.
// Signed zero, infinities and NaNs are handled explicitly.
extern "C" double erf(double value) noexcept;
extern "C" float erff(float value) noexcept;
extern "C" double erfc(double value) noexcept;
extern "C" float erfcf(float value) noexcept;
