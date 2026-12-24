#include <cx/math_minmax.hpp>
#include <cx/errno.hpp>
#include <cstdint>
#include <limits>
#include <cmath>

template<class U, class T> U bits(T value) {
    U result;
    __builtin_memcpy(&result, &value, sizeof result);
    return result;
}

int main() {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    if (fmin(nan, 3.0) != 3.0 || fmin(3.0, nan) != 3.0 || fmax(nan, -4.0) != -4.0) return 1;
    if (bits<std::uint64_t>(fmin(0.0, -0.0)) != 0x8000000000000000ull) return 2;
    if (bits<std::uint64_t>(fmax(-0.0, 0.0)) != 0) return 3;
    if (fdim(9.0, 4.0) != 5.0 || fdim(4.0, 9.0) != 0.0 || !std::isnan(fdim(nan, 1.0))) return 4;
    *cx_errno_location() = 0;
    volatile double hi = std::numeric_limits<double>::max();
    if (!std::isinf(fdim(hi, -hi)) || *cx_errno_location() != CX_ERANGE) return 5;
    *cx_errno_location() = 0;
    const double inf = std::numeric_limits<double>::infinity();
    if (!std::isinf(fdim(inf, 1.0)) || *cx_errno_location() != 0) return 6;
    const float fnan = std::numeric_limits<float>::quiet_NaN();
    if (fminf(fnan, 2.0f) != 2.0f || fmaxf(-0.0f, 0.0f) != 0.0f) return 7;
    if (fdimf(7.0f, 2.0f) != 5.0f || fdimf(2.0f, 7.0f) != 0.0f) return 8;
    return 0;
}
