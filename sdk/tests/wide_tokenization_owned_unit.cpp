// SPDX-License-Identifier: Apache-2.0
#include <cx/wide_tokenization.hpp>

namespace {
bool equal(const wchar_t* a, const wchar_t* b)
{
    while (*a && *a == *b)
    {
        ++a;
        ++b;
    }
    return *a == *b;
}
}

int main()
{
    wchar_t first[] = L",,alpha,beta,,gamma,";
    wchar_t second[] = L"\u03B1\u3001\u03B2\u3001\u03B3";
    wchar_t* first_state = nullptr;
    wchar_t* second_state = nullptr;
    wchar_t* token = wcstok(first, L",", &first_state);
    if (token != first + 2 || !equal(token, L"alpha")) return 1;
    token = wcstok(second, L"\u3001", &second_state);
    if (token != second || !equal(token, L"\u03B1")) return 2;
    token = wcstok(nullptr, L",", &first_state);
    if (!token || !equal(token, L"beta")) return 3;
    token = wcstok(nullptr, L"\u3001", &second_state);
    if (!token || !equal(token, L"\u03B2")) return 4;
    token = wcstok(nullptr, L",", &first_state);
    if (!token || !equal(token, L"gamma")) return 5;
    if (wcstok(nullptr, L",", &first_state)) return 6;
    token = wcstok(nullptr, L"\u3001", &second_state);
    if (!token || !equal(token, L"\u03B3")) return 7;
    if (wcstok(nullptr, L"\u3001", &second_state)) return 8;

    wchar_t whole[] = L"a,b";
    token = wcstok(whole, L"", &first_state);
    if (token != whole || !equal(token, L"a,b")) return 9;
    if (wcstok(nullptr, L"", &first_state)) return 10;
    wchar_t empty[] = L"";
    wchar_t only_delimiters[] = L",,,";
    if (wcstok(empty, L",", &first_state)) return 11;
    if (wcstok(only_delimiters, L",", &first_state)) return 12;
    if (wcstok(whole, L",", nullptr)) return 13;

    wchar_t changing[] = L"a,b;c";
    token = wcstok(changing, L",", &first_state);
    if (!token || !equal(token, L"a")) return 14;
    token = wcstok(nullptr, L";", &first_state);
    if (!token || !equal(token, L"b")) return 15;
    token = wcstok(nullptr, L"", &first_state);
    if (!token || !equal(token, L"c")) return 16;

    wchar_t search[] = L"abc\u3001def";
    if (wcspbrk(search, L"\u3001b") != search + 1) return 17;
    if (wcspbrk(search, L"\u3001") != search + 3) return 18;
    if (wcspbrk(search, L"") || wcspbrk(search, L"xyz")) return 19;
    if (wcspbrk(L"", L"a")) return 20;

    wchar_t destination[10] = L"ab";
    if (wcsncat(destination, L"\u03B1\u03B2\u03B3", 2) != destination) return 21;
    if (!equal(destination, L"ab\u03B1\u03B2")) return 22;
    if (wcsncat(destination, L"ignored", 0) != destination) return 23;
    if (!equal(destination, L"ab\u03B1\u03B2")) return 24;
    wcsncat(destination, L"!", 4);
    if (!equal(destination, L"ab\u03B1\u03B2!")) return 25;
    return 0;
}
