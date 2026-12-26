// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <cx/native_floating_classification.hpp>
#include <cx/math_trig_reduction.hpp>
namespace cx::rt {
inline constexpr long double sine_argument_bound=0x1p20L;
inline constexpr float sine_float_absolute_error=2e-6f;
inline constexpr double sine_double_absolute_error=1e-12;
// Conservative 64 extended-unit-roundoff envelope for bounded
// reduction + degree25/26 alternating terms, default nearest-even.
inline constexpr long double sine_extended_absolute_error=0x1p-58L;
static_assert(sine_argument_bound==cx::detail::math::bounded_trig_maximum_argument);
namespace native_float_detail {
template<class T> static inline bool in_sine_range(T value) noexcept {
    return std::isfinite(value)&&value>=-T(sine_argument_bound)&&value<=T(sine_argument_bound);
}
}
static inline bool try_sine(float value,float& result) noexcept {
    if(!native_float_detail::in_sine_range(value))return false;
    result=value==0?value:static_cast<float>(cx::detail::math::reduced_pair(static_cast<double>(value)).sine);
    return true;
}
static inline bool try_sine(double value,double& result) noexcept {
    if(!native_float_detail::in_sine_range(value))return false;
    result=value==0?value:cx::detail::math::reduced_pair(value).sine;
    return true;
}
static inline bool try_sine(long double value,long double& result) noexcept {
    if(!native_float_detail::in_sine_range(value))return false;
    result=value==0?value:cx::detail::math::reduced_pair_extended(value).sine;
    return true;
}
namespace native_float_detail {
// The larger interval encloses the bounded approximation error and
// endpoint rounding. Both endpoints must round to the same actual
// target representation, including zero sign. Otherwise do not fold.
template<class T> static inline bool certify_sine(T value,T tiny,T& result) noexcept {
    if(!in_sine_range(value))return false;
    if(value>=-tiny&&value<=tiny) {result=value;return true;}
    long double approximate=0;
    if(!try_sine(static_cast<long double>(value),approximate))return false;
    constexpr long double radius=2*sine_extended_absolute_error;
    const T low=static_cast<T>(approximate-radius);
    const T high=static_cast<T>(approximate+radius);
    if(low!=high||std::signbit(low)!=std::signbit(high))return false;
    result=low;return true;
}
}
static inline bool try_constant_sine(float value,float& result) noexcept {
    return native_float_detail::certify_sine(value,0x1p-14f,result);
}
static inline bool try_constant_sine(double value,double& result) noexcept {
    return native_float_detail::certify_sine(value,0x1p-29,result);
}
static inline bool try_constant_sine(long double value,long double& result) noexcept {
    // |sin x - x| <= |x|^3/6: below half the smaller adjacent
    // representable spacing at this bound, including subnormal input.
    // Wider x87 approximations cannot be certified at x87 precision.
    if(!native_float_detail::in_sine_range(value)||value < -0x1p-34L||value > 0x1p-34L)return false;
    result=value;return true;
}
}
