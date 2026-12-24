// SPDX-License-Identifier: Apache-2.0
#include "cx/math_ilogb.hpp"
#include "cx/math_binary.hpp"
#include "cx/errno.hpp"

namespace {
using namespace cx::detail::math;

void set_domain_error() noexcept {
    *cx_errno_location() = CX_EDOM;
}

template<class T>
int integer_logb(T value) noexcept {
    using U = bits_t<T>;
    const U raw = to_bits(value);
    const U magnitude = raw & ~sign<T>;
    if (is_nan<T>(magnitude)) {
        set_domain_error();
        return FP_ILOGBNAN;
    }
    if (!magnitude) {
        set_domain_error();
        return FP_ILOGB0;
    }
    if (magnitude == infinity<T>) {
        set_domain_error();
        return __INT_MAX__;
    }
    U significand;
    int exponent;
    normalize<T>(magnitude, significand, exponent);
    return exponent;
}

template<class Dst, class Src>
void copy_bytes(Dst& dst, const Src& src) noexcept {
    static_assert(sizeof(Dst) == sizeof(Src), "size mismatch");
    unsigned char* out = reinterpret_cast<unsigned char*>(&dst);
    const unsigned char* in = reinterpret_cast<const unsigned char*>(&src);
    for (unsigned i = 0; i < sizeof(Dst); ++i) {
        out[i] = in[i];
    }
}

int clz64(unsigned long long x) noexcept {
    int n = 0;
    if ((x & 0xFFFFFFFF00000000ULL) == 0ULL) { n += 32; x <<= 32; }
    if ((x & 0xFFFF000000000000ULL) == 0ULL) { n += 16; x <<= 16; }
    if ((x & 0xFF00000000000000ULL) == 0ULL) { n += 8;  x <<= 8;  }
    if ((x & 0xF000000000000000ULL) == 0ULL) { n += 4;  x <<= 4;  }
    if ((x & 0xC000000000000000ULL) == 0ULL) { n += 2;  x <<= 2;  }
    if ((x & 0x8000000000000000ULL) == 0ULL) { n += 1; }
    return n;
}

unsigned long long read_u64_le(const unsigned char* p) noexcept {
    unsigned long long v = 0;
    for (int i = 7; i >= 0; --i) {
        v = (v << 8) | static_cast<unsigned long long>(p[i]);
    }
    return v;
}

[[maybe_unused]] unsigned long long read_u64_be(const unsigned char* p) noexcept {
    unsigned long long v = 0;
    for (int i = 0; i < 8; ++i) {
        v = (v << 8) | static_cast<unsigned long long>(p[i]);
    }
    return v;
}

unsigned short read_u16_le(const unsigned char* p) noexcept {
    return static_cast<unsigned short>(p[0] | (static_cast<unsigned>(p[1]) << 8));
}

int integer_logb_long_double(long double value) noexcept {
#if defined(__LDBL_MANT_DIG__) && defined(__LDBL_MAX_EXP__)
#if (__LDBL_MANT_DIG__ == 53) && (__LDBL_MAX_EXP__ == 1024)
    if (sizeof(long double) == sizeof(double)) {
        double as_double = 0.0;
        copy_bytes(as_double, value);
        return integer_logb(as_double);
    }
#elif (__LDBL_MANT_DIG__ == 64) && (__LDBL_MAX_EXP__ == 16384)
    if ((sizeof(long double) == 12 || sizeof(long double) == 16) &&
        sizeof(unsigned long long) == 8 && sizeof(unsigned short) == 2) {
#if !defined(__BYTE_ORDER__) || (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)
        unsigned char bytes[sizeof(long double)]{};
        copy_bytes(bytes, value);
        const unsigned long long sig = read_u64_le(bytes);
        const unsigned short se = read_u16_le(bytes + 8);
        const unsigned int exp_bits = se & 0x7FFFu;
        constexpr unsigned long long explicit_bit = 1ULL << 63;
        if (exp_bits == 0x7FFFu) {
            set_domain_error();
            return (sig == explicit_bit) ? __INT_MAX__ : FP_ILOGBNAN;
        }
        if (exp_bits == 0u) {
            if (sig == 0ULL) {
                set_domain_error();
                return FP_ILOGB0;
            }
            return -16382 - clz64(sig);
        }
        if ((sig & explicit_bit) == 0ULL) {
            if (sig == 0ULL) {
                set_domain_error();
                return FP_ILOGBNAN;
            }
            return static_cast<int>(exp_bits) - 16383 - clz64(sig);
        }
        return static_cast<int>(exp_bits) - 16383;
#else
        (void)value;
        *cx_errno_location() = CX_EINVAL;
        return FP_ILOGBNAN;
#endif
    }
#elif (__LDBL_MANT_DIG__ == 113) && (__LDBL_MAX_EXP__ == 16384)
    if (sizeof(long double) == 16 && sizeof(unsigned long long) == 8) {
        unsigned char bytes[16]{};
        copy_bytes(bytes, value);
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
        const unsigned long long hi = read_u64_be(bytes);
        const unsigned long long lo = read_u64_be(bytes + 8);
#else
        const unsigned long long lo = read_u64_le(bytes);
        const unsigned long long hi = read_u64_le(bytes + 8);
#endif
        const unsigned int exp_bits = static_cast<unsigned int>((hi >> 48) & 0x7FFFu);
        const unsigned long long frac_hi = hi & 0x0000FFFFFFFFFFFFULL;
        if (exp_bits == 0x7FFFu) {
            set_domain_error();
            return (frac_hi == 0ULL && lo == 0ULL) ? __INT_MAX__ : FP_ILOGBNAN;
        }
        if (exp_bits == 0u) {
            if (frac_hi == 0ULL && lo == 0ULL) {
                set_domain_error();
                return FP_ILOGB0;
            }
            if (frac_hi != 0ULL) {
                return -16382 - (clz64(frac_hi) - 15);
            }
            return -16382 - 49 - clz64(lo);
        }
        return static_cast<int>(exp_bits) - 16383;
    }
#endif
#endif
    (void)value;
    *cx_errno_location() = CX_EINVAL;
    return FP_ILOGBNAN;
}
} // namespace

extern "C" int ilogb(double value) noexcept {
    return integer_logb(value);
}

extern "C" int ilogbf(float value) noexcept {
    return integer_logb(value);
}

extern "C" int ilogbl(long double value) noexcept {
    return integer_logb_long_double(value);
}
