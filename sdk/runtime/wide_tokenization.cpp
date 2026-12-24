// SPDX-License-Identifier: Apache-2.0
#include <cx/wide_tokenization.hpp>

using usize = __SIZE_TYPE__;

// Existing runtime span functions.
extern "C" usize wcsspn(const wchar_t* text, const wchar_t* accept);
extern "C" usize wcscspn(const wchar_t* text, const wchar_t* reject);

extern "C" wchar_t* wcstok(wchar_t* text, const wchar_t* delimiters, wchar_t** state)
{
    if (!state)
        return nullptr;

    wchar_t* cursor = text ? text : *state;
    if (!cursor)
        return nullptr;

    cursor += wcsspn(cursor, delimiters);
    if (!*cursor)
    {
        *state = nullptr;
        return nullptr;
    }

    wchar_t* token = cursor;
    cursor += wcscspn(cursor, delimiters);
    if (*cursor)
    {
        *cursor = L'\0';
        *state = cursor + 1;
    }
    else
    {
        *state = nullptr;
    }
    return token;
}

extern "C" wchar_t* wcspbrk(const wchar_t* text, const wchar_t* accept)
{
    const wchar_t* match = text + wcscspn(text, accept);
    return *match ? const_cast<wchar_t*>(match) : nullptr;
}

extern "C" wchar_t* wcsncat(wchar_t* destination, const wchar_t* source, usize count)
{
    wchar_t* end = destination;
    while (*end)
        ++end;

    usize copied = 0;
    while (copied < count && source[copied])
    {
        end[copied] = source[copied];
        ++copied;
    }
    end[copied] = L'\0';
    return destination;
}
