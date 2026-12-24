// SPDX-License-Identifier: Apache-2.0
#pragma once
namespace cx::math {
inline constexpr double trig_maximum_argument = 0x1p20;
inline constexpr double trig_absolute_error_budget = 1e-12;
inline constexpr float trig_float_absolute_error_budget = 2e-6f;
}
// Bounded IEEE profile: finite |x| <= 2^20 radians. NaN propagates; infinity
// and unsupported large finite input return quiet NaN with CX_EDOM.
// sin/cos use the absolute budgets above. tan is their ratio; away from poles
// (|cos(x)| >= 2^-12), a conservative relative/absolute mixed budget is
// 1e-8 * (1 + |tan(x)|), double; 1e-4 * (1 + |tan(x)|), float.
// Nearer a pole the ratio is evaluated but no accuracy bound is claimed.
extern "C" double sin(double value) noexcept;
extern "C" float sinf(float value) noexcept;
extern "C" double cos(double value) noexcept;
extern "C" float cosf(float value) noexcept;
extern "C" double tan(double value) noexcept;
extern "C" float tanf(float value) noexcept;
// Computes both from one reduction. Outputs are committed only on success;
// null outputs set CX_EINVAL. Uses the same supported finite interval.
extern "C" bool cx_math_sincos(double value, double* sine, double* cosine) noexcept;
