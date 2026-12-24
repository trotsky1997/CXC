// SPDX-License-Identifier: Apache-2.0
using usize = __SIZE_TYPE__;

extern "C" usize cx_wcsnlen(const wchar_t* text, usize limit) noexcept
{
    usize count = 0;
    while (count < limit && text[count] != L'\0')
        ++count;
    return count;
}

extern "C" wchar_t* wcschr(const wchar_t* text, wchar_t value)
{
    for (;; ++text) {
        if (*text == value) return const_cast<wchar_t*>(text);
        if (*text == L'\0') return nullptr;
    }
}

extern "C" wchar_t* wcsrchr(const wchar_t* text, wchar_t value)
{
    const wchar_t* found = nullptr;
    for (;; ++text) {
        if (*text == value) found = text;
        if (*text == L'\0') return const_cast<wchar_t*>(found);
    }
}
