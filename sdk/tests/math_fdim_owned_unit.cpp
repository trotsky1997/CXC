// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include "cx/errno.hpp"

namespace {

template <typename T>
bool is_pos_zero(T value) noexcept {
	return value == T(0) && __builtin_signbit(value) == 0;
}

template <typename T>
bool is_pos_inf(T value) noexcept {
	return __builtin_isinf(value) != 0 && __builtin_signbit(value) == 0;
}

template <typename T, typename Fn>
int check_fdim_cases(Fn fn, T max_val, T inf_val, T nan_val, int base_code) noexcept {
	int* const err = cx_errno_location();

	auto reset_errno = [err]() noexcept { *err = 0; };

	// Positive difference (x > y)
	reset_errno();
	if (fn(T(5.5), T(2.0)) != T(3.5) || *err != 0) return base_code + 1;
	if (fn(T(-2.0), T(-5.5)) != T(3.5) || *err != 0) return base_code + 2;
	if (fn(T(3.0), T(-2.0)) != T(5.0) || *err != 0) return base_code + 3;
	if (fn(T(1.0), -T(0)) != T(1.0) || *err != 0) return base_code + 4;
	if (fn(T(0), T(-1.0)) != T(1.0) || *err != 0) return base_code + 5;
	if (fn(-T(0), T(-1.0)) != T(1.0) || *err != 0) return base_code + 6;

	// x <= y and equal signed zeros produce +0
	reset_errno();
	if (!is_pos_zero(fn(T(2.0), T(5.5))) || *err != 0) return base_code + 7;
	if (!is_pos_zero(fn(T(-5.5), T(-2.0))) || *err != 0) return base_code + 8;
	if (!is_pos_zero(fn(T(4.25), T(4.25))) || *err != 0) return base_code + 9;
	if (!is_pos_zero(fn(T(-4.25), T(-4.25))) || *err != 0) return base_code + 10;
	if (!is_pos_zero(fn(T(0), T(0))) || *err != 0) return base_code + 11;
	if (!is_pos_zero(fn(T(0), -T(0))) || *err != 0) return base_code + 12;
	if (!is_pos_zero(fn(-T(0), T(0))) || *err != 0) return base_code + 13;
	if (!is_pos_zero(fn(-T(0), -T(0))) || *err != 0) return base_code + 14;

	// Infinities do not set ERANGE
	reset_errno();
	if (!is_pos_zero(fn(inf_val, inf_val)) || *err != 0) return base_code + 15;
	if (!is_pos_zero(fn(-inf_val, -inf_val)) || *err != 0) return base_code + 16;
	if (!is_pos_zero(fn(-inf_val, inf_val)) || *err != 0) return base_code + 17;
	if (!is_pos_zero(fn(T(1.0), inf_val)) || *err != 0) return base_code + 18;
	if (!is_pos_zero(fn(-inf_val, T(1.0))) || *err != 0) return base_code + 19;
	if (!is_pos_inf(fn(inf_val, T(1.0))) || *err != 0) return base_code + 20;
	if (!is_pos_inf(fn(inf_val, -inf_val)) || *err != 0) return base_code + 21;
	if (!is_pos_inf(fn(T(1.0), -inf_val)) || *err != 0) return base_code + 22;

	// NaN propagation does not set ERANGE
	reset_errno();
	if (__builtin_isnan(fn(nan_val, T(1.0))) == 0 || *err != 0) return base_code + 23;
	if (__builtin_isnan(fn(T(1.0), nan_val)) == 0 || *err != 0) return base_code + 24;
	if (__builtin_isnan(fn(nan_val, nan_val)) == 0 || *err != 0) return base_code + 25;
	if (__builtin_isnan(fn(nan_val, inf_val)) == 0 || *err != 0) return base_code + 26;
	if (__builtin_isnan(fn(inf_val, nan_val)) == 0 || *err != 0) return base_code + 27;
	if (__builtin_isnan(fn(nan_val, -inf_val)) == 0 || *err != 0) return base_code + 28;
	if (__builtin_isnan(fn(-inf_val, nan_val)) == 0 || *err != 0) return base_code + 29;

	// Finite extreme non-overflow vs overflow
	reset_errno();
	if (!is_pos_zero(fn(max_val, max_val)) || *err != 0) return base_code + 30;
	if (!is_pos_zero(fn(-max_val, max_val)) || *err != 0) return base_code + 31;
	if (fn(max_val, T(0)) != max_val || *err != 0) return base_code + 32;

	reset_errno();
	if (!is_pos_inf(fn(max_val, -max_val)) || *err != CX_ERANGE) return base_code + 33;

	return 0;
}

} // namespace

int main() {
	if (const int rc = check_fdim_cases<float>(fdimf, __FLT_MAX__, __builtin_inff(), __builtin_nanf(""), 100)) {
		return rc;
	}
	if (const int rc = check_fdim_cases<double>(fdim, __DBL_MAX__, __builtin_inf(), __builtin_nan(""), 200)) {
		return rc;
	}
	if (const int rc = check_fdim_cases<long double>(fdiml, __LDBL_MAX__, __builtin_infl(), __builtin_nanl(""), 300)) {
		return rc;
	}
	return 0;
}
