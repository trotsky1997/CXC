// SPDX-License-Identifier: Apache-2.0
// The C signatures also serve C++'s const and mutable overloads.
using usize = __SIZE_TYPE__;
using byte = unsigned char;

extern "C" usize strlen(const char* text)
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

extern "C" int strncmp(const char* a, const char* b, usize count)
{
	for (usize i = 0; i < count; ++i)
		if (a[i] == 0 || a[i] != b[i])
			return int(byte(a[i])) - int(byte(b[i]));
	return 0;
}

extern "C" int strcmp(const char* a, const char* b)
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
