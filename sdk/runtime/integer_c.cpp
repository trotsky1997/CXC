// SPDX-License-Identifier: Apache-2.0
#include "include/cx/integer_c.hpp"

extern "C" int abs(int value) noexcept
{
	return value < 0 ? -value : value;
}

extern "C" long labs(long value) noexcept
{
	return value < 0 ? -value : value;
}

extern "C" long long llabs(long long value) noexcept
{
	return value < 0 ? -value : value;
}

extern "C" div_t div(int numerator, int denominator) noexcept
{
	return {numerator / denominator, numerator % denominator};
}

extern "C" ldiv_t ldiv(long numerator, long denominator) noexcept
{
	return {numerator / denominator, numerator % denominator};
}

extern "C" lldiv_t lldiv(long long numerator, long long denominator) noexcept
{
	return {numerator / denominator, numerator % denominator};
}
