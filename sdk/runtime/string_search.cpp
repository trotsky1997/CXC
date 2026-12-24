// SPDX-License-Identifier: Apache-2.0
// Freestanding C string search, span, tokenization, and wide comparison APIs.
using usize = __SIZE_TYPE__;

extern "C" char* strstr(const char* text, const char* needle)
{
	if (!*needle)
		return const_cast<char*>(text);
	for (const char* start = text; *start; ++start)
	{
		const char* a = start;
		const char* b = needle;
		while (*a && *b && *a == *b)
		{
			++a;
			++b;
		}
		if (!*b)
			return const_cast<char*>(start);
	}
	return nullptr;
}

extern "C" usize strspn(const char* text, const char* accept)
{
	usize count = 0;
	for (; text[count]; ++count)
	{
		const char value = text[count];
		const char* item = accept;
		while (*item && *item != value)
			++item;
		if (!*item)
			break;
	}
	return count;
}

extern "C" usize strcspn(const char* text, const char* reject)
{
	usize count = 0;
	for (; text[count]; ++count)
	{
		const char value = text[count];
		const char* item = reject;
		while (*item && *item != value)
			++item;
		if (*item)
			break;
	}
	return count;
}

extern "C" char* strpbrk(const char* text, const char* accept)
{
	for (; *text; ++text)
	{
		const char* item = accept;
		while (*item && *item != *text)
			++item;
		if (*item)
			return const_cast<char*>(text);
	}
	return nullptr;
}

extern "C" char* strtok_r(char* text, const char* delimiters, char** state)
{
	if (!state)
		return nullptr;
	char* cursor = text ? text : *state;
	if (!cursor)
		return nullptr;

	while (*cursor)
	{
		const char* delimiter = delimiters;
		while (*delimiter && *delimiter != *cursor)
			++delimiter;
		if (!*delimiter)
			break;
		++cursor;
	}
	if (!*cursor)
	{
		*state = nullptr;
		return nullptr;
	}

	char* token = cursor;
	while (*cursor)
	{
		const char* delimiter = delimiters;
		while (*delimiter && *delimiter != *cursor)
			++delimiter;
		if (*delimiter)
		{
			*cursor = 0;
			*state = cursor + 1;
			return token;
		}
		++cursor;
	}
	*state = nullptr;
	return token;
}

extern "C" wchar_t* wcsstr(const wchar_t* text, const wchar_t* needle)
{
	if (!*needle)
		return const_cast<wchar_t*>(text);
	for (const wchar_t* start = text; *start; ++start)
	{
		const wchar_t* a = start;
		const wchar_t* b = needle;
		while (*a && *b && *a == *b)
		{
			++a;
			++b;
		}
		if (!*b)
			return const_cast<wchar_t*>(start);
	}
	return nullptr;
}

extern "C" usize wcsspn(const wchar_t* text, const wchar_t* accept)
{
	usize count = 0;
	for (; text[count]; ++count)
	{
		const wchar_t value = text[count];
		const wchar_t* item = accept;
		while (*item && *item != value)
			++item;
		if (!*item)
			break;
	}
	return count;
}

extern "C" usize wcscspn(const wchar_t* text, const wchar_t* reject)
{
	usize count = 0;
	for (; text[count]; ++count)
	{
		const wchar_t value = text[count];
		const wchar_t* item = reject;
		while (*item && *item != value)
			++item;
		if (*item)
			break;
	}
	return count;
}





extern "C" int wcscmp(const wchar_t* a, const wchar_t* b)
{
	while (*a && *a == *b)
	{
		++a;
		++b;
	}
	return *a < *b ? -1 : (*a > *b ? 1 : 0);
}

extern "C" int wcsncmp(const wchar_t* a, const wchar_t* b, usize count)
{
	for (usize i = 0; i < count; ++i)
	{
		if (a[i] != b[i])
			return a[i] < b[i] ? -1 : 1;
		if (!a[i])
			return 0;
	}
	return 0;
}
