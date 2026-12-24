// SPDX-License-Identifier: Apache-2.0
#pragma once
// IEEE binary32/binary64, nearest-even. No dynamic fenv or correct-rounding
// claim. Finite normal outputs: conservative relative error budget 1e-12
// (double), 2e-6 (float); subnormal absolute budget two least subnormal units.
extern "C" double exp(double value) noexcept;
extern "C" float expf(float value) noexcept;
extern "C" double exp2(double value) noexcept;
extern "C" float exp2f(float value) noexcept;
