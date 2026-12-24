// SPDX-License-Identifier: Apache-2.0
#pragma once

#ifdef __cplusplus
extern "C" {
#define CX_FDIM_NOEXCEPT noexcept
#else
#define CX_FDIM_NOEXCEPT
#endif

double fdim(double x, double y) CX_FDIM_NOEXCEPT;
float fdimf(float x, float y) CX_FDIM_NOEXCEPT;
long double fdiml(long double x, long double y) CX_FDIM_NOEXCEPT;

#ifdef __cplusplus
}
#endif
#undef CX_FDIM_NOEXCEPT
