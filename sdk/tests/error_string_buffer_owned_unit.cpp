// SPDX-License-Identifier: Apache-2.0
#include "../runtime/include/cx/error_string_buffer.hpp"
#include "../runtime/include/cx/errno.hpp"

namespace
{
bool equal(const char* a, const char* b) noexcept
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
    char first[64] = {};
    char second[64] = {};
    if (cx_strerror_r(CX_ENOENT, first, sizeof first) != 0 ||
        !equal(first, "No such file or directory"))
        return 1;

    if (cx_strerror_r(CX_EACCES, second, sizeof second) != 0 ||
        !equal(second, "Permission denied") ||
        !equal(first, "No such file or directory"))
        return 2;

    if (cx_strerror_r(-1, second, sizeof second) != CX_EINVAL ||
        !equal(second, "Unknown error"))
        return 3;
    if (cx_strerror_r(9999, second, sizeof second) != CX_EINVAL ||
        !equal(second, "Unknown error"))
        return 4;

    char small[] = {'x', 'x', 'x', 'x', '!'};
    if (cx_strerror_r(CX_ENOENT, small, 4) != CX_ERANGE ||
        !equal(small, "No ") || small[4] != '!')
        return 5;
    if (cx_strerror_r(9999, small, 1) != CX_ERANGE ||
        small[0] != '\0' || small[4] != '!')
        return 6;

    small[0] = 'x';
    if (cx_strerror_r(CX_EINVAL, small, 0) != CX_EINVAL || small[0] != 'x' ||
        cx_strerror_r(CX_EINVAL, nullptr, 8) != CX_EINVAL)
        return 7;

    char exact[17] = {};
    if (cx_strerror_r(CX_EINVAL, exact, sizeof exact) != 0 ||
        !equal(exact, "Invalid argument"))
        return 8;
    return 0;
}
