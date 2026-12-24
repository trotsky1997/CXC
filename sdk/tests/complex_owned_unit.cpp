// SPDX-License-Identifier: Apache-2.0
#include <complex>
#include <cmath>
#include <limits>

namespace {
using C = std::complex<double>;
static_assert(std::is_same_v<C::value_type, double>);
static_assert(C(2.0, 3.0).real() == 2.0);
static_assert(C(2.0, 3.0).imag() == 3.0);
static_assert((C(1, 2) + C(3, 4)) == C(4, 6));
static_assert((C(1, 2) - C(3, 4)) == C(-2, -2));
static_assert((C(1, 2) * C(3, 4)) == C(-5, 10));
static_assert((C(1, 2) + 3.0) == C(4, 2));
static_assert((3.0 - C(1, 2)) == C(2, -2));
}

int main() {
    C z(3.0, 4.0);
    if (std::abs(z) != 5.0 || std::norm(z) != 25.0) return 1;
    if (std::conj(z) != C(3.0, -4.0)) return 2;
    if (std::polar(2.0, 0.0) != C(2.0, 0.0)) return 3;
    if (std::arg(C(0.0, 1.0)) <= 0.0) return 4;
    C quotient = C(1.0, 2.0) / C(3.0, 4.0);
    if (std::abs(quotient - C(0.44, 0.08)) > 1e-14) return 5;
    C root = std::sqrt(C(-3.0, 4.0));
    if (std::abs(root * root - C(-3.0, 4.0)) > 1e-12) return 6;
    C roundtrip = std::exp(std::log(C(2.0, 1.0)));
    if (std::abs(roundtrip - C(2.0, 1.0)) > 1e-12) return 7;
    if (std::abs(std::sin(C(0.25, 0.5)) - C(0.265289707579070, 0.494485971982)) > 1e-10) return 8;
    if (!std::isinf(std::proj(C(std::numeric_limits<double>::infinity(), 2.0)).real())) return 9;
    C mutable_value;
    mutable_value.real(7.0);
    mutable_value.imag(-2.0);
    return mutable_value == C(7.0, -2.0) ? 0 : 10;
}
