// SPDX-License-Identifier: Apache-2.0
#include "cx/math_fdim.hpp"
#include "cx/errno.hpp"

namespace {

template <typename T>
T fdim_impl(T x, T y) noexcept {
	if (__builtin_isnan(x) || __builtin_isnan(y)) return x + y;
	if (!(x > y)) return T(0);
	const T result = x - y;
	if (__builtin_isfinite(x) && __builtin_isfinite(y) && __builtin_isinf(result)) {
		*cx_errno_location() = CX_ERANGE;
	}
	return result;
}

} // namespace

extern "C" double fdim(double x, double y) noexcept { return fdim_impl(x, y); }
extern "C" float fdimf(float x, float y) noexcept { return fdim_impl(x, y); }
extern "C" long double fdiml(long double x, long double y) noexcept { return fdim_impl(x, y); }
