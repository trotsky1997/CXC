// SPDX-License-Identifier: Apache-2.0
#pragma once

// IEEE binary32/binary64 scalar functions. Domain errors set CX_EDOM.
// atanh at either endpoint sets CX_ERANGE. Successful calls leave errno unchanged.
#ifdef __cplusplus
extern "C" {
#define CX_INVERSE_HYPERBOLIC_NOEXCEPT noexcept
#else
#define CX_INVERSE_HYPERBOLIC_NOEXCEPT
#endif
double asinh(double value) CX_INVERSE_HYPERBOLIC_NOEXCEPT;
float asinhf(float value) CX_INVERSE_HYPERBOLIC_NOEXCEPT;
double acosh(double value) CX_INVERSE_HYPERBOLIC_NOEXCEPT;
float acoshf(float value) CX_INVERSE_HYPERBOLIC_NOEXCEPT;
double atanh(double value) CX_INVERSE_HYPERBOLIC_NOEXCEPT;
float atanhf(float value) CX_INVERSE_HYPERBOLIC_NOEXCEPT;
#ifdef __cplusplus
}
#endif
#undef CX_INVERSE_HYPERBOLIC_NOEXCEPT
