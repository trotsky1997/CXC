// SPDX-License-Identifier: Apache-2.0
#include "include/cx/collation.hpp"

namespace
{
constexpr unsigned long long c_locale_tag = 0x43584c4f43414c45ull;
const cx_locale_t initial_c_locale{c_locale_tag};

int compare_c_bytes(const char* left, const char* right) noexcept
{
	for (;;)
	{
		const unsigned char a = static_cast<unsigned char>(*left++);
		const unsigned char b = static_cast<unsigned char>(*right++);
		if (a != b)
			return a < b ? -1 : 1;
		if (a == 0)
			return 0;
	}
}

size_t transform_c_bytes(char* destination, const char* source, size_t capacity) noexcept
{
	size_t length = 0;
	while (source[length] != '\0')
		++length;

	if (capacity != 0)
	{
		const size_t copied = length < capacity - 1 ? length : capacity - 1;
		for (size_t i = 0; i < copied; ++i)
			destination[i] = source[i];
		destination[copied] = '\0';
	}
	return length;
}
}

extern "C" const cx_locale_t* cx_c_locale(void) noexcept
{
	return &initial_c_locale;
}

extern "C" int cx_strcoll_l(const char* left, const char* right, const cx_locale_t* locale) noexcept
{
	if (locale != &initial_c_locale)
		return 0;
	return compare_c_bytes(left, right);
}

extern "C" size_t cx_strxfrm_l(char* destination, const char* source, size_t capacity,
                                  const cx_locale_t* locale) noexcept
{
	if (locale != &initial_c_locale)
	{
		if (capacity != 0)
			destination[0] = '\0';
		return 0;
	}
	return transform_c_bytes(destination, source, capacity);
}

extern "C" int strcoll(const char* left, const char* right) noexcept
{
	return compare_c_bytes(left, right);
}

extern "C" size_t strxfrm(char* destination, const char* source, size_t capacity) noexcept
{
	return transform_c_bytes(destination, source, capacity);
}
