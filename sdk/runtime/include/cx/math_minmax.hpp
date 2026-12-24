// SPDX-License-Identifier: Apache-2.0
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

double fmin(double x, double y) noexcept;
float fminf(float x, float y) noexcept;
double fmax(double x, double y) noexcept;
float fmaxf(float x, float y) noexcept;
double fdim(double x, double y) noexcept;
float fdimf(float x, float y) noexcept;

#ifdef __cplusplus
}
#endif
