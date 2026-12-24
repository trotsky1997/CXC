// SPDX-License-Identifier: Apache-2.0
#include <bit>
#include <cx/bit.hpp>

namespace
{
using namespace cx::rt;

template<class T>
constexpr bool check_unsigned()
{
	constexpr int width = bit_detail::digits<T>();
	constexpr T all = static_cast<T>(~T(0));
	constexpr T top = static_cast<T>(T(1) << (width - 1));
	if (has_single_bit(T(0)) || !has_single_bit(top) || has_single_bit(all)) return false;
	if (bit_width(T(0)) != 0 || bit_width(top) != width || bit_width(all) != width) return false;
	if (bit_floor(T(0)) != 0 || bit_floor(all) != top || bit_floor(T(3)) != T(2)) return false;
	if (bit_ceil(T(0)) != T(1) || bit_ceil(T(1)) != T(1) || bit_ceil(T(3)) != T(4) || bit_ceil(top) != top) return false;
	if (countl_zero(T(0)) != width || countr_zero(T(0)) != width) return false;
	if (countl_one(all) != width || countr_one(all) != width) return false;
	if (countl_zero(T(1)) != width - 1 || countr_zero(top) != width - 1) return false;
	if (countl_one(top) != 1 || countr_one(T(1)) != 1) return false;
	if (popcount(all) != width || popcount(T(0)) != 0 || popcount(top) != 1) return false;
	if (rotl(top, 1) != T(1) || rotr(T(1), 1) != top) return false;
	if (rotl(T(1), -1) != top || rotr(top, -1) != T(1)) return false;
	if (rotl(all, width) != all || rotr(T(3), width) != T(3)) return false;
	constexpr int min_shift = -__INT_MAX__ - 1;
	if (rotl(rotr(T(3), min_shift), min_shift) != T(3)) return false;
	return true;
}

template<class T>
concept accepts_bits = requires(T x) { cx::rt::popcount(x); cx::rt::bit_width(x); };

struct word { unsigned int value; };
static_assert(accepts_bits<unsigned char> && accepts_bits<unsigned long long>);
static_assert(!accepts_bits<bool> && !accepts_bits<int> && !accepts_bits<char>);
static_assert(check_unsigned<unsigned char>());
static_assert(check_unsigned<unsigned short>());
static_assert(check_unsigned<unsigned int>());
static_assert(check_unsigned<unsigned long>());
static_assert(check_unsigned<unsigned long long>());
#ifdef __SIZEOF_INT128__
static_assert(check_unsigned<unsigned __int128>());
#endif
static_assert(bit_cast<word>(42u).value == 42);
static_assert(byteswap(0x1234u) == (sizeof(unsigned int) == 2 ? 0x3412u :
#if __SIZEOF_INT__ == 4
	0x34120000u
#else
	byteswap(byteswap(0x1234u))
#endif
));
static_assert(byteswap(byteswap(-12345)) == -12345);
static_assert(std::bit_width(8u) == 4);
static_assert(std::rotl(1u, 1) == 2u);
static_assert(std::byteswap(static_cast<unsigned char>(0x12)) == 0x12);
static_assert(std::endian::native == cx::rt::endian::native);
}

int main()
{
	return check_unsigned<unsigned long long>() ? 0 : 1;
}
