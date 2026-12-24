// SPDX-License-Identifier: Apache-2.0
#include <cx/stdbit.hpp>
#include <stdbit.h>
#include <cassert>
#include <limits>

using namespace cx::rt;

static_assert(stdc_leading_zeros(static_cast<unsigned char>(0)) == 8);
static_assert(stdc_leading_ones(static_cast<unsigned char>(0xff)) == 8);
static_assert(stdc_trailing_zeros(static_cast<unsigned int>(0)) == bit_detail::digits<unsigned int>());
static_assert(stdc_trailing_ones(static_cast<unsigned short>(0xffff)) == bit_detail::digits<unsigned short>());
static_assert(stdc_count_ones(static_cast<unsigned int>(0xf0f0u)) == 8);
static_assert(stdc_count_zeros(static_cast<unsigned char>(0x0f)) == 4);
static_assert(stdc_has_single_bit(static_cast<unsigned long long>(1) << 63));
static_assert(!stdc_has_single_bit(static_cast<unsigned int>(0)));
static_assert(stdc_bit_width(static_cast<unsigned short>(0x100)) == 9);
static_assert(stdc_bit_floor(static_cast<unsigned int>(99)) == 64);
static_assert(stdc_bit_ceil(static_cast<unsigned int>(99)) == 128);
static_assert(stdc_bit_ceil(static_cast<unsigned int>(0)) == 1);
static_assert(stdc_first_leading_zero(static_cast<unsigned char>(0xff))==0);
static_assert(stdc_first_leading_one(static_cast<unsigned char>(0))==0);
static_assert(stdc_first_leading_one(static_cast<unsigned char>(0x08))==5);
static_assert(stdc_first_trailing_zero(static_cast<unsigned char>(0x07))==4);
static_assert(stdc_first_trailing_one(static_cast<unsigned char>(0x08))==4);
static_assert(__STDC_VERSION_STDBIT_H__==202311L);

int main()
{
	assert(stdc_leading_zeros_ui(1u) == std::numeric_limits<unsigned int>::digits - 1);
	assert(stdc_leading_ones_uc(static_cast<unsigned char>(0xf0)) == 4);
	assert(stdc_trailing_zeros_ul(40ul) == 3);
	assert(stdc_trailing_ones_ull(15ull) == 4);
	assert(stdc_count_ones_us(static_cast<unsigned short>(0xaaaa)) == 8);
	assert(stdc_count_zeros_ui(0u) == std::numeric_limits<unsigned int>::digits);
	assert(stdc_has_single_bit_ui(1024u));
	assert(stdc_bit_width_ull(0x100000000ull) == 33);
	assert(stdc_bit_floor_ui(0u) == 0u);
	assert(stdc_bit_ceil_ui(17u) == 32u);
	assert(stdc_first_leading_zero_uc(static_cast<unsigned char>(0x7f))==1);
	assert(stdc_first_trailing_one_ui(0u)==0);

	unsigned int value = 0x80u;
	assert(stdc_leading_zeros(value) == std::numeric_limits<unsigned int>::digits - 8);
	assert(stdc_count_ones(value) == 1);
	assert(stdc_bit_floor(value) == value);
}
