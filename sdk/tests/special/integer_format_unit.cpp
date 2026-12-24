// SPDX-License-Identifier: Apache-2.0
#include <cstdio>
#include <cx/errno.hpp>

int failure(int line)
{
    (void)std::fprintf(stderr, "integer format unit failed at line %d\n", line);
    return 1;
}
#define EXPECT(condition) do { if (!(condition)) return failure(__LINE__); } while (false)
bool equal(const char* left, const char* right)
{
    while (*left && *left == *right) { ++left; ++right; }
    return *left == *right;
}
int via_va(char* data, __SIZE_TYPE__ capacity, const char* format, ...)
{
    __builtin_va_list args;
    __builtin_va_start(args, format);
    const int result = std::vsnprintf(data, capacity, format, args);
    __builtin_va_end(args);
    return result;
}
int main()
{
    char output[160];
    EXPECT(std::snprintf(nullptr, 0, "%s:%d", "count", 31) == 8);
    char single = '?';
    EXPECT(std::snprintf(&single, 1, "%d", 17) == 2 && single == 0);
    char guarded[8] = {'L', '?', '?', '?', '?', '?', 'M', 'R'};
    EXPECT(std::snprintf(guarded + 1, 5, "%s", "abcdefgh") == 8);
    EXPECT(guarded[0] == 'L' && guarded[6] == 'M' && guarded[7] == 'R');
    EXPECT(equal(guarded + 1, "abcd"));
    EXPECT(std::snprintf(output, sizeof(output), "%+08d", -42) == 8 && equal(output, "-0000042"));
    EXPECT(std::snprintf(output, sizeof(output), "%#08x", 42u) == 8 && equal(output, "0x00002a"));
    EXPECT(std::snprintf(output, sizeof(output), "%-6.3s", "abcdef") == 6 && equal(output, "abc   "));
    EXPECT(std::snprintf(output, sizeof(output), "%*.*d", -7, 4, 12) == 7 && equal(output, "0012   "));
    EXPECT(std::snprintf(output, sizeof(output), "%.*d", -1, 0) == 1 && equal(output, "0"));
    EXPECT(std::snprintf(output, sizeof(output), "%#.0o/%#.0x/%.0d", 0u, 0u, 0) == 3 && equal(output, "0//"));
    EXPECT(std::snprintf(output, sizeof(output), "%hhd:%hhu:%hd:%hu", 257, 257, 65537, 65537) == 7 && equal(output, "1:1:1:1"));
    EXPECT(std::snprintf(output, sizeof(output), "%zu:%td", __SIZE_TYPE__(42), __PTRDIFF_TYPE__(-2)) == 5 && equal(output, "42:-2"));
    EXPECT(std::snprintf(output, sizeof(output), "%lld", -__LONG_LONG_MAX__ - 1) == 20 && equal(output, "-9223372036854775808"));
    EXPECT(std::snprintf(output, sizeof(output), "%llu", ~0ULL) == 20 && equal(output, "18446744073709551615"));
    EXPECT(std::snprintf(output, sizeof(output), "%p", static_cast<void*>(nullptr)) == 3 && equal(output, "0x0"));
    EXPECT(via_va(output, sizeof(output), "%c:%X:%%", 'A', 255u) == 6 && equal(output, "A:FF:%"));
    EXPECT(std::snprintf(output, sizeof(output), "%c", 0) == 1 && !output[0] && !output[1]);
    int untouched = 123;
    EXPECT(via_va(output, sizeof(output), "%n", &untouched) == -1 && untouched == 123);
    EXPECT(*cx_errno_location() == CX_EINVAL && output[0] == 0);
    EXPECT(via_va(output, sizeof(output), "%f", 1.5) == -1 && *cx_errno_location() == CX_EINVAL);
    EXPECT(via_va(output, sizeof(output), "trailing%") == -1 && output[8] == 0);
    EXPECT(via_va(nullptr, 1, "x") == -1 && *cx_errno_location() == CX_EINVAL);
    EXPECT(via_va(nullptr, 0, "%*sX", __INT_MAX__, "") == -1 && *cx_errno_location() == CX_EOVERFLOW);
    EXPECT(std::snprintf(output, sizeof(output), "%d", 9) == 1 && equal(output, "9"));
    return 0;
}
