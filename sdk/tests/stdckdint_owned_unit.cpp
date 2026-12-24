// SPDX-License-Identifier: Apache-2.0
#include <cx/stdckdint.hpp>
#include <stdckdint.h>
#include <climits>
#include <cstdint>
#include <cstdio>

static int failures = 0;
constexpr bool checked_constant(){int n=0;return !cx::checked_add(&n,20,22)&&n==42;}
static_assert(checked_constant());

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        ++failures; \
    } \
} while (false)

static void test_signed_boundaries()
{
    int result = 0;
    CHECK(!ckd_add(&result, INT_MAX, 0) && result == INT_MAX);
    CHECK(!ckd_add(&result, INT_MIN, 0) && result == INT_MIN);
    CHECK(ckd_add(&result, INT_MAX, 1) && result == INT_MIN);
    CHECK(ckd_add(&result, INT_MIN, -1) && result == INT_MAX);
    CHECK(!ckd_sub(&result, INT_MIN, INT_MIN) && result == 0);
    CHECK(!ckd_sub(&result, INT_MAX, INT_MAX) && result == 0);
    CHECK(ckd_sub(&result, INT_MIN, 1) && result == INT_MAX);
    CHECK(ckd_sub(&result, INT_MAX, -1) && result == INT_MIN);
    CHECK(!ckd_mul(&result, INT_MIN, 1) && result == INT_MIN);
    CHECK(ckd_mul(&result, INT_MIN, -1) && result == INT_MIN);
    CHECK(!ckd_mul(&result, INT_MIN, 0) && result == 0);
    CHECK(!ckd_mul(&result, -7, -6) && result == 42);
    CHECK(ckd_mul(&result, INT_MAX, 2) && result == -2);
}

static void test_unsigned_boundaries()
{
    unsigned int result = 0;
    CHECK(!ckd_add(&result, UINT_MAX, 0u) && result == UINT_MAX);
    CHECK(ckd_add(&result, UINT_MAX, 1u) && result == 0u);
    CHECK(!ckd_sub(&result, UINT_MAX, UINT_MAX) && result == 0u);
    CHECK(ckd_sub(&result, 0u, 1u) && result == UINT_MAX);
    CHECK(!ckd_mul(&result, UINT_MAX, 1u) && result == UINT_MAX);
    CHECK(ckd_mul(&result, UINT_MAX, 2u) && result == UINT_MAX - 1u);
    CHECK(!ckd_mul(&result, UINT_MAX, 0u) && result == 0u);
    CHECK(ckd_add(&result, -1, 0u) && result == UINT_MAX);
    CHECK(!ckd_add(&result, -1, 2u) && result == 1u);
    CHECK(!ckd_sub(&result, 0u, -1) && result == 1u);
    CHECK(ckd_mul(&result, -2, 3u) && result == UINT_MAX - 5u);
}

static void test_mixed_destinations()
{
    signed char small = 0;
    unsigned char byte = 0;
    CHECK(!cx::checked_add(&small, SCHAR_MAX - 1, 1u) && small == SCHAR_MAX);
    CHECK(cx::checked_add(&small, SCHAR_MAX, 1u) && small == SCHAR_MIN);
    CHECK(!cx::checked_sub(&small, 0u, -SCHAR_MIN - 1) && small == SCHAR_MIN + 1);
    CHECK(cx::checked_sub(&small, SCHAR_MIN, 1u) && small == SCHAR_MAX);
    CHECK(!cx::checked_add(&byte, -1, UCHAR_MAX) && byte == UCHAR_MAX - 1);
    CHECK(cx::checked_add(&byte, UCHAR_MAX, 1) && byte == 0);
    CHECK(cx::checked_mul(&byte, -1, 1u) && byte == UCHAR_MAX);
    CHECK(!cx::checked_mul(&byte, -1, 0u) && byte == 0);

    std::uintmax_t wide = 0;
    std::intmax_t signed_wide = 0;
    CHECK(!cx::checked_add(&wide, INTMAX_MIN, INTMAX_MAX) == false);
    CHECK(wide == UINTMAX_MAX);
    CHECK(!cx::checked_sub(&signed_wide, UINTMAX_MAX, UINTMAX_MAX) && signed_wide == 0);
    CHECK(!cx::checked_add(&signed_wide, INTMAX_MIN, UINTMAX_MAX) && signed_wide == INTMAX_MAX);
    CHECK(cx::checked_mul(&wide, UINTMAX_MAX, UINTMAX_MAX) && wide == 1);
    CHECK(cx::checked_add(&wide, UINTMAX_MAX, 1u) && wide == 0);
    CHECK(!cx::checked_mul(&signed_wide, INTMAX_MIN, 1) && signed_wide == INTMAX_MIN);
    CHECK(cx::checked_mul(&signed_wide, INTMAX_MIN, -1) && signed_wide == INTMAX_MIN);
}

static void test_single_evaluation()
{
    int result = 0;
    int a = 2;
    int b = 3;
    int index = 0;
    int results[1] = {0};
    CHECK(!ckd_add(&results[index++], a++, b++));
    CHECK(index == 1 && a == 3 && b == 4 && results[0] == 5);
    CHECK(!cx::checked_sub(&result, a++, b++) && result == -1);
    CHECK(a == 4 && b == 5);
}

int main()
{
    test_signed_boundaries();
    test_unsigned_boundaries();
    test_mixed_destinations();
    test_single_evaluation();
    return failures == 0 ? 0 : 1;
}
