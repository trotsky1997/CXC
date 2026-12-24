#ifndef CX_MATH_NEXT_HPP
#define CX_MATH_NEXT_HPP

extern "C" double nextafter(double value, double direction) noexcept;
extern "C" float nextafterf(float value, float direction) noexcept;
extern "C" int ilogb(double value) noexcept;
extern "C" int ilogbf(float value) noexcept;
extern "C" double logb(double value) noexcept;
extern "C" float logbf(float value) noexcept;

#endif
