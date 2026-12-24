// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include "cx/errno.hpp"

namespace {
int failures = 0;

void check(bool condition) noexcept {
    if (!condition) {
        ++failures;
    }
}

void clear_errno() noexcept {
    *cx_errno_location() = 0;
}

void check_domain_errno() noexcept {
    check(*cx_errno_location() == CX_EDOM);
}

template<class T, class U>
T from_raw_bits(U bits) noexcept {
    static_assert(sizeof(T) == sizeof(U), "size mismatch");
    T out{};
    unsigned char* dst = reinterpret_cast<unsigned char*>(&out);
    const unsigned char* src = reinterpret_cast<const unsigned char*>(&bits);
    for (unsigned i = 0; i < sizeof(T); ++i) {
        dst[i] = src[i];
    }
    return out;
}

#if defined(__LDBL_MANT_DIG__) && defined(__LDBL_MAX_EXP__)
#if (__LDBL_MANT_DIG__ == 64) && (__LDBL_MAX_EXP__ == 16384)
long double make_x87_ld(unsigned short se, unsigned long long sig) noexcept {
    long double out = 0.0L;
    unsigned char* dst = reinterpret_cast<unsigned char*>(&out);
    for (int i = 0; i < 8; ++i) {
        dst[i] = static_cast<unsigned char>((sig >> (i * 8)) & 0xFFu);
    }
    dst[8] = static_cast<unsigned char>(se & 0xFFu);
    dst[9] = static_cast<unsigned char>((se >> 8) & 0xFFu);
    return out;
}
#elif (__LDBL_MANT_DIG__ == 113) && (__LDBL_MAX_EXP__ == 16384)
long double make_f128_ld(unsigned long long hi, unsigned long long lo) noexcept {
    long double out = 0.0L;
    unsigned char* dst = reinterpret_cast<unsigned char*>(&out);
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
    for (int i = 0; i < 8; ++i) {
        dst[i] = static_cast<unsigned char>((hi >> ((7 - i) * 8)) & 0xFFu);
        dst[8 + i] = static_cast<unsigned char>((lo >> ((7 - i) * 8)) & 0xFFu);
    }
#else
    for (int i = 0; i < 8; ++i) {
        dst[i] = static_cast<unsigned char>((lo >> (i * 8)) & 0xFFu);
        dst[8 + i] = static_cast<unsigned char>((hi >> (i * 8)) & 0xFFu);
    }
#endif
    return out;
}
#endif
#endif

void test_float() noexcept {
    clear_errno();
    check(ilogbf(1.0f) == 0 && *cx_errno_location() == 0);
    check(ilogbf(-1.0f) == 0 && *cx_errno_location() == 0);
    check(ilogbf(2.0f) == 1 && *cx_errno_location() == 0);
    check(ilogbf(0.5f) == -1 && *cx_errno_location() == 0);
    check(ilogbf(-3.75f) == 1 && *cx_errno_location() == 0);
    check(ilogbf(0x1p127f) == 127 && *cx_errno_location() == 0);
    check(ilogbf(0x1p-126f) == -126 && *cx_errno_location() == 0);
    check(ilogbf(0x1p-127f) == -127 && *cx_errno_location() == 0);
    check(ilogbf(0x1.8p-140f) == -140 && *cx_errno_location() == 0);
    check(ilogbf(0x1p-149f) == -149 && *cx_errno_location() == 0);
    check(ilogbf(-0x1p-149f) == -149 && *cx_errno_location() == 0);

    clear_errno();
    check(ilogbf(0.0f) == FP_ILOGB0);
    check_domain_errno();

    clear_errno();
    check(ilogbf(-0.0f) == FP_ILOGB0);
    check_domain_errno();

    const float pos_inf = from_raw_bits<float>(0x7F800000u);
    const float neg_inf = from_raw_bits<float>(0xFF800000u);
    const float qnan = from_raw_bits<float>(0x7FC00000u);
    const float snan = from_raw_bits<float>(0x7F800001u);

    clear_errno();
    check(ilogbf(pos_inf) == __INT_MAX__);
    check_domain_errno();

    clear_errno();
    check(ilogbf(neg_inf) == __INT_MAX__);
    check_domain_errno();

    clear_errno();
    check(ilogbf(qnan) == FP_ILOGBNAN);
    check_domain_errno();

    clear_errno();
    check(ilogbf(snan) == FP_ILOGBNAN);
    check_domain_errno();
}

void test_double() noexcept {
    clear_errno();
    check(ilogb(1.0) == 0 && *cx_errno_location() == 0);
    check(ilogb(-1.0) == 0 && *cx_errno_location() == 0);
    check(ilogb(2.0) == 1 && *cx_errno_location() == 0);
    check(ilogb(0.25) == -2 && *cx_errno_location() == 0);
    check(ilogb(0x1p1023) == 1023 && *cx_errno_location() == 0);
    check(ilogb(0x1p-1022) == -1022 && *cx_errno_location() == 0);
    check(ilogb(0x1p-1023) == -1023 && *cx_errno_location() == 0);
    check(ilogb(0x1.4p-1050) == -1050 && *cx_errno_location() == 0);
    check(ilogb(0x1p-1074) == -1074 && *cx_errno_location() == 0);
    check(ilogb(-0x1p-1074) == -1074 && *cx_errno_location() == 0);

    clear_errno();
    check(ilogb(0.0) == FP_ILOGB0);
    check_domain_errno();

    clear_errno();
    check(ilogb(-0.0) == FP_ILOGB0);
    check_domain_errno();

    const double pos_inf = from_raw_bits<double>(0x7FF0000000000000ULL);
    const double neg_inf = from_raw_bits<double>(0xFFF0000000000000ULL);
    const double qnan = from_raw_bits<double>(0x7FF8000000000000ULL);
    const double snan = from_raw_bits<double>(0x7FF0000000000001ULL);

    clear_errno();
    check(ilogb(pos_inf) == __INT_MAX__);
    check_domain_errno();

    clear_errno();
    check(ilogb(neg_inf) == __INT_MAX__);
    check_domain_errno();

    clear_errno();
    check(ilogb(qnan) == FP_ILOGBNAN);
    check_domain_errno();

    clear_errno();
    check(ilogb(snan) == FP_ILOGBNAN);
    check_domain_errno();
}

void test_long_double() noexcept {
    clear_errno();
    check(ilogbl(1.0L) == 0 && *cx_errno_location() == 0);
    check(ilogbl(-1.0L) == 0 && *cx_errno_location() == 0);
    check(ilogbl(2.0L) == 1 && *cx_errno_location() == 0);
    check(ilogbl(0.5L) == -1 && *cx_errno_location() == 0);
    check(ilogbl(0x1p100L) == 100 && *cx_errno_location() == 0);
    check(ilogbl(0x1p-100L) == -100 && *cx_errno_location() == 0);

    clear_errno();
    check(ilogbl(0.0L) == FP_ILOGB0);
    check_domain_errno();

    clear_errno();
    check(ilogbl(-0.0L) == FP_ILOGB0);
    check_domain_errno();

#if defined(__LDBL_MANT_DIG__) && defined(__LDBL_MAX_EXP__)
#if (__LDBL_MANT_DIG__ == 53) && (__LDBL_MAX_EXP__ == 1024)
    if (sizeof(long double) == sizeof(double)) {
        clear_errno();
        check(ilogbl(0x1p1023L) == 1023 && *cx_errno_location() == 0);
        check(ilogbl(0x1p-1022L) == -1022 && *cx_errno_location() == 0);
        check(ilogbl(0x1p-1023L) == -1023 && *cx_errno_location() == 0);
        check(ilogbl(0x1p-1074L) == -1074 && *cx_errno_location() == 0);

        clear_errno();
        check(ilogbl(from_raw_bits<long double>(0x7FF0000000000000ULL)) == __INT_MAX__);
        check_domain_errno();

        clear_errno();
        check(ilogbl(from_raw_bits<long double>(0xFFF0000000000000ULL)) == __INT_MAX__);
        check_domain_errno();

        clear_errno();
        check(ilogbl(from_raw_bits<long double>(0x7FF8000000000000ULL)) == FP_ILOGBNAN);
        check_domain_errno();
    }
#elif (__LDBL_MANT_DIG__ == 64) && (__LDBL_MAX_EXP__ == 16384)
    if (sizeof(long double) == 12 || sizeof(long double) == 16) {
        clear_errno();
        check(ilogbl(0x1p16383L) == 16383 && *cx_errno_location() == 0);
        check(ilogbl(0x1p-16382L) == -16382 && *cx_errno_location() == 0);
        check(ilogbl(0x1p-16383L) == -16383 && *cx_errno_location() == 0);
        check(ilogbl(0x1p-16445L) == -16445 && *cx_errno_location() == 0);

        clear_errno();
        check(ilogbl(make_x87_ld(0x7FFFu, 1ULL << 63)) == __INT_MAX__);
        check_domain_errno();

        clear_errno();
        check(ilogbl(make_x87_ld(0xFFFFu, 1ULL << 63)) == __INT_MAX__);
        check_domain_errno();

        clear_errno();
        check(ilogbl(make_x87_ld(0x7FFFu, (1ULL << 63) | (1ULL << 62))) == FP_ILOGBNAN);
        check_domain_errno();

        clear_errno();
        check(ilogbl(make_x87_ld(0x7FFFu, (1ULL << 63) | 1ULL)) == FP_ILOGBNAN);
        check_domain_errno();
    }
#elif (__LDBL_MANT_DIG__ == 113) && (__LDBL_MAX_EXP__ == 16384)
    if (sizeof(long double) == 16) {
        clear_errno();
        check(ilogbl(0x1p16383L) == 16383 && *cx_errno_location() == 0);
        check(ilogbl(0x1p-16382L) == -16382 && *cx_errno_location() == 0);
        check(ilogbl(0x1p-16383L) == -16383 && *cx_errno_location() == 0);
        check(ilogbl(0x1p-16494L) == -16494 && *cx_errno_location() == 0);

        clear_errno();
        check(ilogbl(make_f128_ld(0x7FFF000000000000ULL, 0ULL)) == __INT_MAX__);
        check_domain_errno();

        clear_errno();
        check(ilogbl(make_f128_ld(0xFFFF000000000000ULL, 0ULL)) == __INT_MAX__);
        check_domain_errno();

        clear_errno();
        check(ilogbl(make_f128_ld(0x7FFF800000000000ULL, 0ULL)) == FP_ILOGBNAN);
        check_domain_errno();
    }
#endif
#endif
}
} // namespace

int main() {
    test_float();
    test_double();
    test_long_double();
    return failures == 0 ? 0 : 1;
}
