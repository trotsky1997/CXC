// SPDX-License-Identifier: Apache-2.0
// The C signatures also serve C++'s const and mutable overloads.
using usize = __SIZE_TYPE__;
using byte = unsigned char;

extern "C" usize strlen(const char* text) noexcept
{
	usize i = 0;
	while (text[i])
		++i;
	return i;
}

extern "C" usize strnlen(const char* text, usize limit)
{
	usize i = 0;
	while (i < limit && text[i])
		++i;
	return i;
}

extern "C" int strncmp(const char* a, const char* b, usize count) noexcept
{
	for (usize i = 0; i < count; ++i)
		if (a[i] == 0 || a[i] != b[i])
			return int(byte(a[i])) - int(byte(b[i]));
	return 0;
}

extern "C" int strcmp(const char* a, const char* b) noexcept
{
	while (*a && *a == *b)
	{
		++a;
		++b;
	}
	return int(byte(*a)) - int(byte(*b));
}

extern "C" char* strchr(const char* s, int c)
{
	for (;; ++s)
	{
		if (*s == static_cast<char>(c))
			return const_cast<char*>(s);
		if (!*s)
			return nullptr;
	}
}

extern "C" char* strrchr(const char* s, int c)
{
	const char* last = nullptr;
	do
	{
		if (*s == static_cast<char>(c))
			last = s;
	} while (*s++);
	return const_cast<char*>(last);
}

extern "C" void* memchr(const void* ptr, int c, usize count)
{
	auto s = static_cast<const byte*>(ptr);
	for (usize i = 0; i < count; ++i)
		if (s[i] == byte(c))
			return const_cast<byte*>(s + i);
	return nullptr;
}

// wchar_t is 16 bits on Windows and 32 bits on the Linux target. Counts
// are always in code units and ordering uses the target's wchar_t type.
extern "C" usize wcslen(const wchar_t* s)
{
	usize n = 0;
	while (s[n])
		++n;
	return n;
}

extern "C" wchar_t* wmemcpy(wchar_t* dst, const wchar_t* src, usize n)
{
	for (usize i = 0; i < n; ++i)
		dst[i] = src[i];
	return dst;
}

extern "C" wchar_t* wmemmove(wchar_t* dst, const wchar_t* src, usize n)
{
	if (reinterpret_cast<__UINTPTR_TYPE__>(dst) > reinterpret_cast<__UINTPTR_TYPE__>(src))
		while (n)
		{
			--n;
			dst[n] = src[n];
		}
	else
		for (usize i = 0; i < n; ++i)
			dst[i] = src[i];
	return dst;
}

extern "C" wchar_t* wmemset(wchar_t* dst, wchar_t value, usize n)
{
	for (usize i = 0; i < n; ++i)
		dst[i] = value;
	return dst;
}

extern "C" int wmemcmp(const wchar_t* a, const wchar_t* b, usize n)
{
	for (usize i = 0; i < n; ++i)
		if (a[i] != b[i])
			return a[i] < b[i] ? -1 : 1;
	return 0;
}

extern "C" wchar_t* wmemchr(const wchar_t* s, wchar_t value, usize n)
{
	for (usize i = 0; i < n; ++i)
		if (s[i] == value)
			return const_cast<wchar_t*>(s + i);
	return nullptr;
}
