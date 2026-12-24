// SPDX-License-Identifier: Apache-2.0
#pragma once
extern "C" double asin(double value) noexcept;
extern "C" float asinf(float value) noexcept;
extern "C" double acos(double value) noexcept;
extern "C" float acosf(float value) noexcept;
extern "C" double atan(double value) noexcept;
extern "C" float atanf(float value) noexcept;
extern "C" double atan2(double y,double x) noexcept;
extern "C" float atan2f(float y,float x) noexcept;
// Principal real-domain results, including signed-zero/infinity atan2
// quadrants. asin/acos outside [-1,1] return NaN and CX_EDOM.
// Conservative absolute budget: 2e-12 double / 2e-6 float, nearest-even.
// No correct-rounding or dynamic floating-environment claim.
