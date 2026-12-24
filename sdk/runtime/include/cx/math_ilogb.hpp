// SPDX-License-Identifier: Apache-2.0
#ifndef CX_MATH_ILOGB_HPP
#define CX_MATH_ILOGB_HPP

// Integer exponents for binary32/binary64 and the recognized binary64,
// little-endian x87 or IEEE binary128 long-double representation. Unsupported
// long-double layouts return FP_ILOGBNAN with CX_EINVAL. No dynamic fenv ABI.

#ifndef FP_ILOGB0
#define FP_ILOGB0 (-__INT_MAX__ - 1)
#endif

#ifndef FP_ILOGBNAN
#define FP_ILOGBNAN (-__INT_MAX__ - 1)
#endif

#ifdef __cplusplus
extern "C" {
#define CX_ILOGB_NOEXCEPT noexcept
#else
#define CX_ILOGB_NOEXCEPT
#endif
int ilogb(double value) CX_ILOGB_NOEXCEPT;
int ilogbf(float value) CX_ILOGB_NOEXCEPT;
int ilogbl(long double value) CX_ILOGB_NOEXCEPT;
#ifdef __cplusplus
}
#endif
#undef CX_ILOGB_NOEXCEPT

#endif
