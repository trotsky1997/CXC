// SPDX-License-Identifier: Apache-2.0
#ifndef CX_MATH_REMQUO_HPP
#define CX_MATH_REMQUO_HPP

extern "C" double remquo(double x, double y, int* quotient) noexcept;
extern "C" float remquof(float x, float y, int* quotient) noexcept;

#endif // CX_MATH_REMQUO_HPP
