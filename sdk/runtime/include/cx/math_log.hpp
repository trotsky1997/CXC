// SPDX-License-Identifier: Apache-2.0
#pragma once
// Positive finite IEEE inputs, including subnormals. Conservative absolute
// error budget 1e-12 (double), 2e-4 (float). Near one, the reduced series avoids
// subtracting large logarithms. No correct-rounding/dynamic-fenv claim.
extern "C" double log(double value) noexcept;
extern "C" float logf(float value) noexcept;
extern "C" double log2(double value) noexcept;
extern "C" float log2f(float value) noexcept;
