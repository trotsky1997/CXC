// SPDX-License-Identifier: Apache-2.0
// Freestanding string copy and concatenation routines. Counts are in code units.
using usize = __SIZE_TYPE__;

extern "C" char* strcpy(char* destination, const char* source)
{
	char* result = destination;
	while ((*destination++ = *source++) != '\0')
		;
	return result;
}

extern "C" char* strncpy(char* destination, const char* source, usize count)
{
	char* result = destination;
	usize i = 0;
	while (i < count && source[i] != '\0')
	{
		destination[i] = source[i];
		++i;
	}
	while (i < count)
		destination[i++] = '\0';
	return result;
}

extern "C" char* strcat(char* destination, const char* source)
{
	char* result = destination;
	while (*destination)
		++destination;
	while ((*destination++ = *source++) != '\0')
		;
	return result;
}

extern "C" char* strncat(char* destination, const char* source, usize count)
{
	char* result = destination;
	while (*destination)
		++destination;
	usize i = 0;
	while (i < count && source[i] != '\0')
	{
		destination[i] = source[i];
		++i;
	}
	destination[i] = '\0';
	return result;
}

extern "C" wchar_t* wcscpy(wchar_t* destination, const wchar_t* source)
{
	wchar_t* result = destination;
	while ((*destination++ = *source++) != L'\0')
		;
	return result;
}

extern "C" wchar_t* wcsncpy(wchar_t* destination, const wchar_t* source, usize count)
{
	wchar_t* result = destination;
	usize i = 0;
	while (i < count && source[i] != L'\0')
	{
		destination[i] = source[i];
		++i;
	}
	while (i < count)
		destination[i++] = L'\0';
	return result;
}

extern "C" wchar_t* wcscat(wchar_t* destination, const wchar_t* source)
{
	wchar_t* result = destination;
	while (*destination)
		++destination;
	while ((*destination++ = *source++) != L'\0')
		;
	return result;
}


