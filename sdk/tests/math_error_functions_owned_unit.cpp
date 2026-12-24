// SPDX-License-Identifier: Apache-2.0
#include "cx/math_error_functions.hpp"
#include "cx/math_binary.hpp"

namespace {
using namespace cx::detail::math;

double absolute(double x) noexcept { return x < 0.0 ? -x : x; }
bool close_relative(double actual, double expected, double tolerance) noexcept {
    return absolute(actual - expected) <= absolute(expected) * tolerance;
}
struct reference {
    double x;
    double erf_value;
    double erfc_value;
};
// Rounded reference values of the real functions.
constexpr reference cases[] = {
    {0.000001, 0.0000011283791670951363, 0.99999887162083290486},
    {0.125, 0.14031620480133381739, 0.85968379519866618261},
    {0.5, 0.52049987781304653768, 0.47950012218695346232},
    {1.0, 0.84270079294971486934, 0.15729920705028513066},
    {1.5, 0.96610514647531072707, 0.03389485352468927293},
    {2.0, 0.99532226501895273416, 0.00467773498104726584},
    {4.0, 0.99999998458274209972, 1.5417257900280019e-8},
    {8.0, 1.0, 1.1224297172982927e-29},
    {20.0, 1.0, 5.3958656116079009e-176}
};
}

int main() {
    for (const auto& item : cases) {
        const double x = item.x;
        if (!close_relative(::erf(x), item.erf_value, 3e-12)) return 1;
        if (!close_relative(::erfc(x), item.erfc_value, 3e-12)) return 2;
        if (!close_relative(::erf(-x), -item.erf_value, 3e-12)) return 3;
        if (!close_relative(::erfc(-x), 2.0 - item.erfc_value, 3e-12)) return 4;
        const float f = static_cast<float>(x);
        // The last reference tail is below the binary32 range.
        if (!close_relative(::erff(f), item.erf_value, 3e-6)) return 5;
        if (!close_relative(::erff(-f), -item.erf_value, 3e-6)) return 6;
        if (!close_relative(::erfcf(-f), 2.0 - item.erfc_value, 3e-6)) return 7;
        if (x < 10.0 && !close_relative(::erfcf(f), item.erfc_value, 3e-6)) return 8;
    }
    const double negative_zero = from_bits<double>(sign<double>);
    const float negative_zero_f = from_bits<float>(sign<float>);
    if (to_bits(::erf(negative_zero)) != sign<double>) return 9;
    if (to_bits(::erff(negative_zero_f)) != sign<float>) return 10;
    if (::erfc(negative_zero) != 1.0 || ::erfcf(negative_zero_f) != 1.0f) return 11;
    const double inf = from_bits<double>(infinity<double>);
    const float inf_f = from_bits<float>(infinity<float>);
    if (::erf(inf) != 1.0 || ::erf(-inf) != -1.0) return 12;
    if (::erff(inf_f) != 1.0f || ::erff(-inf_f) != -1.0f) return 13;
    if (::erfc(inf) != 0.0 || ::erfc(-inf) != 2.0) return 14;
    if (::erfcf(inf_f) != 0.0f || ::erfcf(-inf_f) != 2.0f) return 15;
    const double nan = quiet_nan<double>();
    const float nan_f = quiet_nan<float>();
    if (!is_nan<double>(to_bits(::erf(nan)) & ~sign<double>) ||
        !is_nan<double>(to_bits(::erfc(nan)) & ~sign<double>)) return 16;
    if (!is_nan<float>(to_bits(::erff(nan_f)) & ~sign<float>) ||
        !is_nan<float>(to_bits(::erfcf(nan_f)) & ~sign<float>)) return 17;
    // A representable subnormal tail must survive the exponential scaling.
    const auto tail = to_bits(::erfc(27.0));
    if (tail == 0 || tail >= hidden<double>) return 18;
    if (to_bits(::erfc(28.0)) != 0 || to_bits(::erfcf(11.0f)) != 0) return 19;
    // Exercise both sides of the piecewise boundary.
    const double below = from_bits<double>(to_bits(1.0) - 1);
    const double above = from_bits<double>(to_bits(1.0) + 1);
    if (!close_relative(::erfc(below), cases[3].erfc_value, 3e-12) ||
        !close_relative(::erfc(above), cases[3].erfc_value, 3e-12)) return 20;
    return 0;
}
