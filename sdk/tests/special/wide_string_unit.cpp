// SPDX-License-Identifier: Apache-2.0
#include <cwchar>

int main() {
    int status = 0;
    const wchar_t text[] = {L'a', static_cast<wchar_t>(0x00E9), L'c', L'\0'};
    wchar_t copy[5] = {};

    if (std::wcslen(text) != 3) status |= 1;
    if (std::wcscmp(text, L"a\u00E9c") != 0) status |= 2;
    if (std::wcscmp(L"b", L"a") <= 0 || std::wcscmp(L"a", L"b") >= 0) status |= 4;
    if (std::wcsncmp(text, L"a\u00E9x", 2) != 0 ||
        std::wcsncmp(text, L"a\u00E9x", 3) >= 0) status |= 8;
    if (std::wcscpy(copy, text) != copy || std::wcscmp(copy, text) != 0) status |= 16;

    wchar_t padded[5] = {L'x', L'x', L'x', L'x', L'x'};
    if (std::wcsncpy(padded, L"xy", 4) != padded || padded[0] != L'x' ||
        padded[1] != L'y' || padded[2] != L'\0' || padded[3] != L'\0' ||
        padded[4] != L'x') status |= 32;
    wchar_t truncated[3] = {};
    std::wcsncpy(truncated, text, 2);
    if (truncated[0] != L'a' || truncated[1] != static_cast<wchar_t>(0x00E9) ||
        truncated[2] != L'\0') status |= 64;

    if (std::wcschr(text, static_cast<wchar_t>(0x00E9)) != text + 1 ||
        std::wcschr(text, L'\0') != text + 3 || std::wcschr(text, L'z') != nullptr)
        status |= 128;
    const wchar_t repeated[] = {L'a', L'b', L'a', L'\0'};
    if (std::wcsrchr(repeated, L'a') != repeated + 2 ||
        std::wcsrchr(repeated, L'\0') != repeated + 3) status |= 256;
    if (std::wcsspn(L"aaabx", L"ab") != 4 ||
        std::wcscspn(L"aaabx", L"bx") != 3) status |= 512;

    wchar_t source[] = {L'1', static_cast<wchar_t>(0x00E9), L'3', L'\0'};
    wchar_t destination[4] = {};
    if (std::wmemcpy(destination, source, 3) != destination ||
        destination[1] != static_cast<wchar_t>(0x00E9)) status |= 1024;
    wchar_t forward[] = {L'a', L'b', L'c', L'd', L'\0'};
    std::wmemmove(forward + 1, forward, 3);
    if (forward[0] != L'a' || forward[1] != L'a' || forward[2] != L'b' ||
        forward[3] != L'c') status |= 2048;
    wchar_t backward[] = {L'a', L'b', L'c', L'd', L'\0'};
    std::wmemmove(backward, backward + 1, 3);
    if (backward[0] != L'b' || backward[1] != L'c' || backward[2] != L'd')
        status |= 4096;
    if (std::wmemcmp(L"abc", L"abd", 3) >= 0 ||
        std::wmemcmp(L"abd", L"abc", 3) <= 0 ||
        std::wmemcmp(L"abc", L"abc", 3) != 0) status |= 8192;

    wchar_t filled[4] = {};
    if (std::wmemset(filled, static_cast<wchar_t>(0x00E9), 3) != filled ||
        filled[0] != filled[1] || filled[1] != filled[2] || filled[3] != L'\0' ||
        std::wmemchr(filled, static_cast<wchar_t>(0x00E9), 3) != filled ||
        std::wmemchr(filled, L'\0', 3) != nullptr) status |= 16384;

    const wchar_t terminated[] = {L'q', L'\0', L'r'};
    if (std::cx_wcsnlen(terminated, 3) != 1 ||
        std::cx_wcsnlen(terminated, 0) != 0 ||
        std::cx_wcsnlen(terminated + 2, 0) != 0 ||
        std::cx_wcsnlen(terminated + 2, 1) != 1) status |= 32768;
    if (std::wcsncmp(text, text, 0) != 0 ||
        std::wmemcpy(destination, source, 0) != destination ||
        std::wmemmove(destination, source, 0) != destination ||
        std::wmemcmp(destination, source, 0) != 0 ||
        std::wmemset(destination, L'z', 0) != destination ||
        std::wmemchr(destination, L'z', 0) != nullptr) status |= 65536;

    return status;
}
