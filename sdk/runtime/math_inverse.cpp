// SPDX-License-Identifier: Apache-2.0
#include "cx/math_inverse.hpp"
#include "cx/math_binary.hpp"
#include "cx/math_sqrt.hpp"
#include "cx/errno.hpp"
namespace {
using namespace cx::detail::math;
constexpr double pi=3.141592653589793238462643383279502884;
constexpr double half_pi=1.570796326794896619231321691639751442;
constexpr double quarter_pi=0.785398163397448309615660845819875721;
double small_atan(double value) noexcept {
    const double square=value*value;
    double term=value,sum=value;
    for(int n=3;n<=61;n+=2){term*=-square;sum+=term/static_cast<double>(n);}
    return sum;
}
double unit_atan(double value) noexcept {
    if(value>0.41421356237309504880)
        return quarter_pi+small_atan((value-1.0)/(value+1.0));
    return small_atan(value);
}
double positive_atan(double value) noexcept {
    return value>1.0?half_pi-unit_atan(1.0/value):unit_atan(value);
}
double positive_angle(double y,double x) noexcept {
    return y>x?half_pi-positive_atan(x/y):positive_atan(y/x);
}
template<class T> T arc_tangent(T value) noexcept {
    const auto raw=to_bits(value),magnitude=raw&~sign<T>;
    if(is_nan<T>(magnitude)) return quiet_nan<T>(raw);
    if(!magnitude) return value;
    const double angle=magnitude==infinity<T>?half_pi:
        positive_atan(static_cast<double>(from_bits<T>(magnitude)));
    return static_cast<T>((raw&sign<T>)?-angle:angle);
}
template<class T> T angle(T y,T x) noexcept {
    const auto yb=to_bits(y),xb=to_bits(x);
    const auto ay=yb&~sign<T>,ax=xb&~sign<T>;
    if(is_nan<T>(ay)) return quiet_nan<T>(yb);
    if(is_nan<T>(ax)) return quiet_nan<T>(xb);
    const bool negative_y=(yb&sign<T>)!=0,negative_x=(xb&sign<T>)!=0;
    double result;
    if(!ay) {
        if(!negative_x) return y;
        result=pi;
    } else if(!ax) result=half_pi;
    else if(ay==infinity<T>) result=ax==infinity<T>?(negative_x?3.0*quarter_pi:quarter_pi):half_pi;
    else if(ax==infinity<T>) {
        if(!negative_x) return from_bits<T>(negative_y?sign<T>:0);
        result=pi;
    } else {
        const double a=static_cast<double>(from_bits<T>(ay));
        const double b=static_cast<double>(from_bits<T>(ax));
        result=positive_angle(a,b);
        if(negative_x) result=pi-result;
    }
    T output=static_cast<T>(negative_y?-result:result);
    if(ay && (to_bits(output)&~sign<T>)<hidden<T>) *cx_errno_location()=CX_ERANGE;
    return output;
}
template<class T> T inverse(T value,bool cosine) noexcept {
    const auto raw=to_bits(value),magnitude=raw&~sign<T>;
    if(is_nan<T>(magnitude)) return quiet_nan<T>(raw);
    if(magnitude>to_bits(T(1))) {
        *cx_errno_location()=CX_EDOM;
        return quiet_nan<T>();
    }
    const double x=static_cast<double>(value);
    if(cosine) {
        if(x==1.0) return T(0);
        if(x==-1.0) return static_cast<T>(pi);
        return static_cast<T>(2.0*positive_angle(::sqrt(1.0-x),::sqrt(1.0+x)));
    }
    if(!magnitude) return value;
    if(x==1.0) return static_cast<T>(half_pi);
    if(x==-1.0) return static_cast<T>(-half_pi);
    const double root=::sqrt((1.0-x)*(1.0+x));
    const double result=positive_angle(x<0.0?-x:x,root);
    return static_cast<T>(x<0.0?-result:result);
}
}
extern "C" double atan(double value) noexcept { return arc_tangent(value); }
extern "C" float atanf(float value) noexcept { return arc_tangent(value); }
extern "C" double atan2(double y,double x) noexcept { return angle(y,x); }
extern "C" float atan2f(float y,float x) noexcept { return angle(y,x); }
extern "C" double asin(double value) noexcept { return inverse(value,false); }
extern "C" float asinf(float value) noexcept { return inverse(value,false); }
extern "C" double acos(double value) noexcept { return inverse(value,true); }
extern "C" float acosf(float value) noexcept { return inverse(value,true); }
