// SPDX-License-Identifier: Apache-2.0
#include "include/cx/cstdlib.hpp"
#include "include/cx/errno.hpp"
namespace {
bool whitespace(char c) noexcept { return c == ' ' || (c >= '\t' && c <= '\r'); }
int digit(char c) noexcept {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'z') return c - 'a' + 10;
    if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
    return -1;
}
template<class U> struct Parsed { U magnitude{}; bool negative{}, overflow{}; };
template<class U> Parsed<U> magnitude(const char* text, char** end, int base,
                                     U positive_limit, U negative_limit) noexcept {
    Parsed<U> result;
    if (end) *end = const_cast<char*>(text);
    if (!text || (base != 0 && (base < 2 || base > 36))) {
        *cx_errno_location() = CX_EINVAL;
        return result;
    }
    const char* p = text;
    while (whitespace(*p)) ++p;
    if (*p == '-' || *p == '+') { result.negative = *p == '-'; ++p; }
    if ((base == 0 || base == 16) && p[0] == '0' && (p[1] == 'x' || p[1] == 'X') &&
        digit(p[2]) >= 0 && digit(p[2]) < 16) { p += 2; base = 16; }
    else if ((base == 0 || base == 2) && p[0] == '0' && (p[1] == 'b' || p[1] == 'B') &&
             (p[2] == '0' || p[2] == '1')) { p += 2; base = 2; }
    else if (base == 0) base = *p == '0' ? 8 : 10;
    const char* first = p;
    const U limit = result.negative ? negative_limit : positive_limit;
    for (int value; (value = digit(*p)) >= 0 && value < base; ++p) {
        const U d = static_cast<U>(value);
        if (result.magnitude > (limit - d) / static_cast<U>(base)) result.overflow = true;
        else if (!result.overflow) result.magnitude = result.magnitude * static_cast<U>(base) + d;
    }
    if (p == first) { result.negative = false; return result; }
    if (end) *end = const_cast<char*>(p);
    if (result.overflow) { result.magnitude = limit; *cx_errno_location() = CX_ERANGE; }
    return result;
}
}
extern "C" long strtol(const char* text, char** end, int base) noexcept {
    constexpr unsigned long maximum = __LONG_MAX__;
    auto value = magnitude<unsigned long>(text, end, base, maximum, maximum + 1UL);
    if (value.negative && value.magnitude == maximum + 1UL) return -__LONG_MAX__ - 1L;
    const long result = static_cast<long>(value.magnitude);
    return value.negative ? -result : result;
}
extern "C" unsigned long strtoul(const char* text, char** end, int base) noexcept {
    constexpr auto maximum = static_cast<unsigned long>(-1);
    auto value = magnitude<unsigned long>(text, end, base, maximum, maximum);
    return value.negative && !value.overflow ? 0UL - value.magnitude : value.magnitude;
}
extern "C" long long strtoll(const char* text, char** end, int base) noexcept {
    constexpr unsigned long long maximum = __LONG_LONG_MAX__;
    auto value = magnitude<unsigned long long>(text, end, base, maximum, maximum + 1ULL);
    if (value.negative && value.magnitude == maximum + 1ULL) return -__LONG_LONG_MAX__ - 1LL;
    const long long result = static_cast<long long>(value.magnitude);
    return value.negative ? -result : result;
}
extern "C" unsigned long long strtoull(const char* text, char** end, int base) noexcept {
    constexpr auto maximum = static_cast<unsigned long long>(-1);
    auto value = magnitude<unsigned long long>(text, end, base, maximum, maximum);
    return value.negative && !value.overflow ? 0ULL - value.magnitude : value.magnitude;
}
extern "C" int atoi(const char* text) noexcept { return static_cast<int>(strtol(text, nullptr, 10)); }
extern "C" long atol(const char* text) noexcept { return strtol(text, nullptr, 10); }
extern "C" long long atoll(const char* text) noexcept { return strtoll(text, nullptr, 10); }
