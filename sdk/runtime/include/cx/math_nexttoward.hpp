// SPDX-License-Identifier: Apache-2.0
#ifndef CX_MATH_NEXTTOWARD_HPP
#define CX_MATH_NEXTTOWARD_HPP

#ifdef __cplusplus
extern "C" {
#define CX_NEXTTOWARD_NOEXCEPT noexcept
#else
#define CX_NEXTTOWARD_NOEXCEPT
#endif

double nexttoward(double value, long double direction) CX_NEXTTOWARD_NOEXCEPT;
float nexttowardf(float value, long double direction) CX_NEXTTOWARD_NOEXCEPT;
long double nexttowardl(long double value, long double direction) CX_NEXTTOWARD_NOEXCEPT;

#ifdef __cplusplus
}
#endif
#undef CX_NEXTTOWARD_NOEXCEPT

#endif
