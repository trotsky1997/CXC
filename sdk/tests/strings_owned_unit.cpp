// SPDX-License-Identifier: Apache-2.0
#include <cx/strings.hpp>
#include <strings.h>
#include <limits.h>

// Volatile function pointers keep calls directed at the runtime symbols.
namespace {
int (*volatile call_ffs)(int) noexcept = &::ffs;
int (*volatile call_ffsl)(long) noexcept = &::ffsl;
int (*volatile call_ffsll)(long long) noexcept = &::ffsll;
int (*volatile call_strcasecmp)(const char*, const char*) noexcept = &::strcasecmp;
int (*volatile call_strncasecmp)(const char*, const char*, size_t) noexcept = &::strncasecmp;
int (*volatile call_bcmp)(const void*, const void*, size_t) noexcept = &::bcmp;
void (*volatile call_bcopy)(const void*, void*, size_t) noexcept = &::bcopy;
void (*volatile call_bzero)(void*, size_t) noexcept = &::bzero;
}

#define CHECK(expr) do { if (!(expr)) return __LINE__; } while (false)

int main()
{
	CHECK(call_ffs(0) == 0);
	CHECK(call_ffs(1) == 1);
	CHECK(call_ffs(12) == 3);
	CHECK(call_ffs(-1) == 1);
	CHECK(call_ffs(INT_MIN) == int(sizeof(int) * CHAR_BIT));
	CHECK(call_ffsl(0L) == 0);
	CHECK(call_ffsl(40L) == 4);
	CHECK(call_ffsl(LONG_MIN) == int(sizeof(long) * CHAR_BIT));
	CHECK(call_ffsll(0LL) == 0);
	CHECK(call_ffsll(1LL << 40) == 41);
	CHECK(call_ffsll(LLONG_MIN) == int(sizeof(long long) * CHAR_BIT));

	CHECK(call_strcasecmp("", "") == 0);
	CHECK(call_strcasecmp("AbC", "aBc") == 0);
	CHECK(call_strcasecmp("abc", "ABCD") < 0);
	CHECK(call_strcasecmp("Z", "a") > 0);
	const char high[] = { static_cast<char>(0xff), 0 };
	const char low[] = { static_cast<char>(0x80), 0 };
	CHECK(call_strcasecmp(high, low) > 0);
	CHECK(call_strcasecmp(low, high) < 0);
	CHECK(call_strncasecmp("abcX", "ABCY", 3) == 0);
	CHECK(call_strncasecmp("abcX", "ABCY", 4) < 0);
	CHECK(call_strncasecmp("x", "y", 0) == 0);
	CHECK(call_strncasecmp("A", "a", 100) == 0);
	const char bounded_a[] = { 'A', 'B' };
	const char bounded_b[] = { 'a', 'b' };
	CHECK(call_strncasecmp(bounded_a, bounded_b, 2) == 0);

	unsigned char a[] = { 1, 2, 3, 4, 5, 6 };
	unsigned char b[] = { 1, 2, 9, 4, 5, 6 };
	CHECK(call_bcmp(a, b, 0) == 0);
	CHECK(call_bcmp(a, b, 2) == 0);
	CHECK(call_bcmp(a, b, 3) != 0);
	call_bcopy(a, b, sizeof(a));
	CHECK(call_bcmp(a, b, sizeof(a)) == 0);
	call_bcopy(a, a + 1, 5);
	const unsigned char right[] = { 1, 1, 2, 3, 4, 5 };
	CHECK(call_bcmp(a, right, sizeof(a)) == 0);
	call_bcopy(a + 1, a, 5);
	const unsigned char left[] = { 1, 2, 3, 4, 5, 5 };
	CHECK(call_bcmp(a, left, sizeof(a)) == 0);
	call_bcopy(a, a, sizeof(a));
	CHECK(call_bcmp(a, left, sizeof(a)) == 0);
	call_bzero(a + 1, 3);
	const unsigned char zeroed[] = { 1, 0, 0, 0, 5, 5 };
	CHECK(call_bcmp(a, zeroed, sizeof(a)) == 0);
	call_bzero(a, 0);
	CHECK(call_bcmp(a, zeroed, sizeof(a)) == 0);
	call_bzero(a, sizeof(a));
	const unsigned char zeros[sizeof(a)] = {};
	CHECK(call_bcmp(a, zeros, sizeof(a)) == 0);
	return 0;
}

#undef CHECK
