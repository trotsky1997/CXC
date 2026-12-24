// SPDX-License-Identifier: Apache-2.0
#pragma once

// IEEE binary32/binary64, round-to-nearest-even. No dynamic fenv or
// correct-rounding claim. Requires the cx exp/expm1 implementations.
#ifdef __cplusplus
extern "C" {
#define CX_HYPERBOLIC_NOEXCEPT noexcept
#else
#define CX_HYPERBOLIC_NOEXCEPT
#endif
double sinh(double value) CX_HYPERBOLIC_NOEXCEPT;
float sinhf(float value) CX_HYPERBOLIC_NOEXCEPT;
double cosh(double value) CX_HYPERBOLIC_NOEXCEPT;
float coshf(float value) CX_HYPERBOLIC_NOEXCEPT;
double tanh(double value) CX_HYPERBOLIC_NOEXCEPT;
float tanhf(float value) CX_HYPERBOLIC_NOEXCEPT;
#ifdef __cplusplus
}
#endif
#undef CX_HYPERBOLIC_NOEXCEPT
