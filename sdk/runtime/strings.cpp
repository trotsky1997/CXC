// SPDX-License-Identifier: Apache-2.0
#include <cx/strings.hpp>

// Memory primitives supplied by the freestanding runtime.
extern "C" int memcmp(const void* lhs, const void* rhs, size_t n);
extern "C" void* memmove(void* dst, const void* src, size_t n);
extern "C" void* memset(void* dst, int value, size_t n);

namespace {
template<class U>
constexpr int first_set(U value) noexcept
{
	if (!value)
		return 0;
	int position = 1;
	while (!(value & U(1)))
	{
		value >>= 1;
		++position;
	}
	return position;
}

constexpr unsigned char ascii_lower(unsigned char c) noexcept
{
	return c >= 0x41 && c <= 0x5a ? static_cast<unsigned char>(c + 0x20) : c;
}
}

extern "C" int ffs(int value) noexcept
{
	return first_set(static_cast<unsigned int>(value));
}

extern "C" int ffsl(long value) noexcept
{
	return first_set(static_cast<unsigned long>(value));
}

extern "C" int ffsll(long long value) noexcept
{
	return first_set(static_cast<unsigned long long>(value));
}

extern "C" int strcasecmp(const char* lhs, const char* rhs) noexcept
{
	for (;;)
	{
		const auto a = ascii_lower(static_cast<unsigned char>(*lhs++));
		const auto b = ascii_lower(static_cast<unsigned char>(*rhs++));
		if (a != b || !a)
			return int(a) - int(b);
	}
}

extern "C" int strncasecmp(const char* lhs, const char* rhs, size_t n) noexcept
{
	while (n)
	{
		const auto a = ascii_lower(static_cast<unsigned char>(*lhs++));
		const auto b = ascii_lower(static_cast<unsigned char>(*rhs++));
		if (a != b || !a)
			return int(a) - int(b);
		--n;
	}
	return 0;
}

extern "C" int bcmp(const void* lhs, const void* rhs, size_t n) noexcept
{
	return n ? memcmp(lhs, rhs, n) : 0;
}

extern "C" void bcopy(const void* src, void* dst, size_t n) noexcept
{
	if (n)
		memmove(dst, src, n);
}

extern "C" void bzero(void* dst, size_t n) noexcept
{
	if (n)
		memset(dst, 0, n);
}
