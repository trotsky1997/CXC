// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/scalar_hash_core.hpp>

// This specialization is deliberately limited to Native binary64
// representation. It does not guess a host layout or support other
// floating formats, strings, cryptographic hashing or std::hash.
#if !defined(__FLT_RADIX__) || !defined(__DBL_MANT_DIG__) || \
    !defined(__DBL_MAX_EXP__) || !defined(__DBL_MIN_EXP__) || \
    __FLT_RADIX__ != 2 || __DBL_MANT_DIG__ != 53 || \
    __DBL_MAX_EXP__ != 1024 || __DBL_MIN_EXP__ != -1021
#error "Native floating hash prerequisite requires binary64 double"
#endif
namespace cx::rt {
static_assert(sizeof(double) == sizeof(std::uint64_t) && sizeof(double) == 8);

template<> struct scalar_hash<double> {
    constexpr std::size_t operator()(double value) const noexcept {
        const std::uint64_t bits = __builtin_bit_cast(std::uint64_t,value);
        // Both representations of zero denote an equal value. No floating
        // arithmetic or comparison is needed, including for NaN encodings.
        return (bits & 0x7fffffffffffffffUL) == 0
            ? 0 : static_cast<std::size_t>(bits);
    }
};

} // namespace cx::rt
