#ifndef CX_BASIC_MATH_HPP
#define CX_BASIC_MATH_HPP

extern "C" double fabs(double value) noexcept;
extern "C" float fabsf(float value) noexcept;
extern "C" double copysign(double magnitude, double sign) noexcept;
extern "C" float copysignf(float magnitude, float sign) noexcept;
extern "C" double trunc(double value) noexcept;
extern "C" float truncf(float value) noexcept;
extern "C" double floor(double value) noexcept;
extern "C" float floorf(float value) noexcept;
extern "C" double ceil(double value) noexcept;
extern "C" float ceilf(float value) noexcept;
extern "C" double round(double value) noexcept;
extern "C" float roundf(float value) noexcept;

#endif
