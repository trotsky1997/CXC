// SPDX-License-Identifier: Apache-2.0
#ifndef CX_BIT_HPP
#define CX_BIT_HPP

namespace cx::rt
{
namespace bit_detail
{
template<class T> inline constexpr bool unsigned_integer = false;
template<> inline constexpr bool unsigned_integer<unsigned char> = true;
template<> inline constexpr bool unsigned_integer<unsigned short> = true;
template<> inline constexpr bool unsigned_integer<unsigned int> = true;
template<> inline constexpr bool unsigned_integer<unsigned long> = true;
template<> inline constexpr bool unsigned_integer<unsigned long long> = true;
#ifdef __SIZEOF_INT128__
template<> inline constexpr bool unsigned_integer<unsigned __int128> = true;
#endif

template<class T> inline constexpr bool integer = unsigned_integer<T>;
template<> inline constexpr bool integer<bool> = true;
template<> inline constexpr bool integer<char> = true;
template<> inline constexpr bool integer<signed char> = true;
template<> inline constexpr bool integer<short> = true;
template<> inline constexpr bool integer<int> = true;
template<> inline constexpr bool integer<long> = true;
template<> inline constexpr bool integer<long long> = true;
template<> inline constexpr bool integer<wchar_t> = true;
template<> inline constexpr bool integer<char8_t> = true;
template<> inline constexpr bool integer<char16_t> = true;
template<> inline constexpr bool integer<char32_t> = true;
#ifdef __SIZEOF_INT128__
template<> inline constexpr bool integer<__int128> = true;
#endif

template<class T>
constexpr int digits() noexcept
{
	T value = static_cast<T>(~T(0));
	int n = 0;
	while (value != 0)
	{
		++n;
		value = static_cast<T>(value >> 1);
	}
	return n;
}

template<__SIZE_TYPE__ N>
struct byte_storage
{
	unsigned char bytes[N];
};
}

// The compiler intrinsic also permits constant evaluation when the types allow it.
template<class To, class From>
	requires(sizeof(To) == sizeof(From) && __is_trivially_copyable(To) && __is_trivially_copyable(From))
constexpr To bit_cast(const From& value) noexcept { return __builtin_bit_cast(To, value); }

enum class endian {
	little = 1234,
	big = 4321,
#if defined(_WIN32) || (defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
	native = little
#elif defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
	native = big
#else
#error "native endian is not defined for this target"
#endif
};

template<class T> requires bit_detail::unsigned_integer<T>
constexpr bool has_single_bit(T value) noexcept {
	return value != 0 && static_cast<T>(value & static_cast<T>(value - 1)) == 0;
}

template<class T> requires bit_detail::unsigned_integer<T>
constexpr int countl_zero(T value) noexcept {
	const int width = bit_detail::digits<T>();
	if (!value) return width;
	T mask = static_cast<T>(T(1) << (width - 1));
	int result = 0;
	while (!(value & mask)) { ++result; mask = static_cast<T>(mask >> 1); }
	return result;
}

template<class T> requires bit_detail::unsigned_integer<T>
constexpr int countr_zero(T value) noexcept {
	if (!value) return bit_detail::digits<T>();
	int result = 0;
	while (!(value & T(1))) { ++result; value = static_cast<T>(value >> 1); }
	return result;
}

template<class T> requires bit_detail::unsigned_integer<T>
constexpr int countl_one(T value) noexcept { return countl_zero(static_cast<T>(~value)); }
template<class T> requires bit_detail::unsigned_integer<T>
constexpr int countr_one(T value) noexcept { return countr_zero(static_cast<T>(~value)); }

template<class T> requires bit_detail::unsigned_integer<T>
constexpr int popcount(T value) noexcept {
	int result = 0;
	while (value) { value = static_cast<T>(value & static_cast<T>(value - 1)); ++result; }
	return result;
}

template<class T> requires bit_detail::unsigned_integer<T>
constexpr int bit_width(T value) noexcept { return bit_detail::digits<T>() - countl_zero(value); }

template<class T> requires bit_detail::unsigned_integer<T>
constexpr T bit_floor(T value) noexcept {
	return value ? static_cast<T>(T(1) << (bit_width(value) - 1)) : T(0);
}

template<class T> requires bit_detail::unsigned_integer<T>
constexpr T bit_ceil(T value) noexcept {
	if (value <= 1) return T(1);
	const int width = bit_width(static_cast<T>(value - 1));
	// The standard requires a representable result. Fail without performing
	// an invalid shift if that precondition is violated, including constexpr.
	if (width == bit_detail::digits<T>()) __builtin_trap();
	return static_cast<T>(T(1) << width);
}

template<class T> requires bit_detail::unsigned_integer<T>
constexpr T rotl(T value, int shift) noexcept {
	const int width = bit_detail::digits<T>();
	int amount = shift % width;
	if (amount < 0) amount += width;
	if (!amount) return value;
	return static_cast<T>(static_cast<T>(value << amount) | static_cast<T>(value >> (width - amount)));
}

template<class T> requires bit_detail::unsigned_integer<T>
constexpr T rotr(T value, int shift) noexcept {
	const int width = bit_detail::digits<T>();
	int amount = shift % width;
	if (amount < 0) amount += width;
	if (!amount) return value;
	return static_cast<T>(static_cast<T>(value >> amount) | static_cast<T>(value << (width - amount)));
}

template<class T> requires bit_detail::integer<T>
constexpr T byteswap(T value) noexcept {
	auto source = bit_cast<bit_detail::byte_storage<sizeof(T)>>(value);
	bit_detail::byte_storage<sizeof(T)> result{};
	for (__SIZE_TYPE__ i = 0; i < sizeof(T); ++i) result.bytes[i] = source.bytes[sizeof(T) - 1 - i];
	return bit_cast<T>(result);
}

} // namespace cx::rt

#endif
