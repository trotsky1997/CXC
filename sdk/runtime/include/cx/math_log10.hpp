// SPDX-License-Identifier: Apache-2.0
#pragma once
// IEEE binary32/binary64 logarithms. Uses the cxlib real logarithm.
// No correct-rounding or dynamic floating-point environment guarantee.
#ifdef __cplusplus
extern "C" {
#define CX_LOG10_NOEXCEPT noexcept
#else
#define CX_LOG10_NOEXCEPT
#endif
double log10(double value) CX_LOG10_NOEXCEPT;
float log10f(float value) CX_LOG10_NOEXCEPT;
#ifdef __cplusplus
}
#endif
#undef CX_LOG10_NOEXCEPT
