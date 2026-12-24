// SPDX-License-Identifier: Apache-2.0
#pragma once
extern "C" double hypot(double x,double y) noexcept;
extern "C" float hypotf(float x,float y) noexcept;
extern "C" double pow(double base,double exponent) noexcept;
extern "C" float powf(float base,float exponent) noexcept;
// IEEE binary32/64, nearest-even. hypot has a 1e-12 double / 2e-6 float
// normal-output relative budget. pow's conservative normal-output budget is
// 1e-8 double / 1e-4 float when |exponent|<=1024. Other real-domain inputs
// are evaluated but have no stated accuracy budget. No correct-rounding claim.
