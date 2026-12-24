#ifndef CX_MATH_SCALE_HPP
#define CX_MATH_SCALE_HPP

extern "C" double frexp(double value, int* exponent) noexcept;
extern "C" float frexpf(float value, int* exponent) noexcept;
extern "C" double ldexp(double value, int exponent) noexcept;
extern "C" float ldexpf(float value, int exponent) noexcept;
extern "C" double scalbn(double value, int exponent) noexcept;
extern "C" float scalbnf(float value, int exponent) noexcept;
extern "C" double modf(double value, double* integral) noexcept;
extern "C" float modff(float value, float* integral) noexcept;

#endif
