// SPDX-License-Identifier: Apache-2.0
#include "cx/math_minmax.hpp"
#include "cx/errno.hpp"

using uint32_t = __UINT32_TYPE__;
using uint64_t = __UINT64_TYPE__;

namespace {

template <typename T, typename U>
U bits_of(T value) noexcept {
	U bits;
	__builtin_memcpy(&bits, &value, sizeof(bits));
	return bits;
}

template <typename T, typename U>
T value_of(U bits) noexcept {
	T value;
	__builtin_memcpy(&value, &bits, sizeof(value));
	return value;
}

float min_impl(float x, float y) noexcept {
	const uint32_t a = bits_of<float, uint32_t>(x), b = bits_of<float, uint32_t>(y);
	const bool an = (a & 0x7f800000u) == 0x7f800000u && (a & 0x007fffffu);
	const bool bn = (b & 0x7f800000u) == 0x7f800000u && (b & 0x007fffffu);
	if (an) return bn ? x : y;
	if (bn) return x;
	if ((a & 0x7fffffffu) == 0 && (b & 0x7fffffffu) == 0) return value_of<float, uint32_t>(a | b);
	return x < y ? x : (y < x ? y : x);
}
float max_impl(float x, float y) noexcept {
	const uint32_t a = bits_of<float, uint32_t>(x), b = bits_of<float, uint32_t>(y);
	const bool an = (a & 0x7f800000u) == 0x7f800000u && (a & 0x007fffffu);
	const bool bn = (b & 0x7f800000u) == 0x7f800000u && (b & 0x007fffffu);
	if (an) return bn ? x : y;
	if (bn) return x;
	if ((a & 0x7fffffffu) == 0 && (b & 0x7fffffffu) == 0) return value_of<float, uint32_t>(a & b);
	return x > y ? x : (y > x ? y : x);
}

double min_impl(double x, double y) noexcept {
	const uint64_t a = bits_of<double, uint64_t>(x), b = bits_of<double, uint64_t>(y);
	const bool an = (a & 0x7ff0000000000000ull) == 0x7ff0000000000000ull && (a & 0x000fffffffffffffull);
	const bool bn = (b & 0x7ff0000000000000ull) == 0x7ff0000000000000ull && (b & 0x000fffffffffffffull);
	if (an) return bn ? x : y;
	if (bn) return x;
	if ((a & 0x7fffffffffffffffull) == 0 && (b & 0x7fffffffffffffffull) == 0) return value_of<double, uint64_t>(a | b);
	return x < y ? x : (y < x ? y : x);
}
double max_impl(double x, double y) noexcept {
	const uint64_t a = bits_of<double, uint64_t>(x), b = bits_of<double, uint64_t>(y);
	const bool an = (a & 0x7ff0000000000000ull) == 0x7ff0000000000000ull && (a & 0x000fffffffffffffull);
	const bool bn = (b & 0x7ff0000000000000ull) == 0x7ff0000000000000ull && (b & 0x000fffffffffffffull);
	if (an) return bn ? x : y;
	if (bn) return x;
	if ((a & 0x7fffffffffffffffull) == 0 && (b & 0x7fffffffffffffffull) == 0) return value_of<double, uint64_t>(a & b);
	return x > y ? x : (y > x ? y : x);
}

}

extern "C" double fmin(double x, double y) noexcept { return min_impl(x, y); }
extern "C" float fminf(float x, float y) noexcept { return min_impl(x, y); }
extern "C" double fmax(double x, double y) noexcept { return max_impl(x, y); }
extern "C" float fmaxf(float x, float y) noexcept { return max_impl(x, y); }
