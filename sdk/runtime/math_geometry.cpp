// SPDX-License-Identifier: Apache-2.0
#include "cx/math_geometry.hpp"
#define CX_RT_PRIVATE_MATH 1
#include "cx/math_binary.hpp"
#undef CX_RT_PRIVATE_MATH
#include "cx/math_sqrt.hpp"
#include "cx/math_exp.hpp"
#include "cx/math_log.hpp"
#include "cx/errno.hpp"
namespace {
using namespace cx::detail::math;
struct integer_kind { bool integral; bool odd; };
template<class T> integer_kind integer_exponent(T value) noexcept {
    const auto raw=to_bits(value)&~sign<T>;
    if(!raw) return {true,false};
    const int exponent=int(raw>>binary<T>::fraction)-binary<T>::bias;
    if(exponent<0) return {false,false};
    if(exponent>int(binary<T>::fraction)) return {true,false};
    const auto significand=(raw&fraction_mask<T>)|hidden<T>;
    const unsigned shift=binary<T>::fraction-unsigned(exponent);
    if(significand&((bits_t<T>(1)<<shift)-1)) return {false,false};
    return {true,((significand>>shift)&1)!=0};
}
template<class T> T signed_result(double result,bool negative) noexcept {
    T output=static_cast<T>(result);
    auto raw=to_bits(output);
    if(raw==infinity<T> || raw<hidden<T>) *cx_errno_location()=CX_ERANGE;
    return from_bits<T>(raw|(negative?sign<T>:0));
}
template<class T> T length(T x,T y) noexcept {
    const auto xb=to_bits(x),yb=to_bits(y);
    const auto ax=xb&~sign<T>,ay=yb&~sign<T>;
    if(ax==infinity<T> || ay==infinity<T>) return from_bits<T>(infinity<T>);
    if(is_nan<T>(ax)) return quiet_nan<T>(xb);
    if(is_nan<T>(ay)) return quiet_nan<T>(yb);
    double a=static_cast<double>(from_bits<T>(ax)),b=static_cast<double>(from_bits<T>(ay));
    if(a<b){const double temporary=a;a=b;b=temporary;}
    if(b==0.0) return static_cast<T>(a);
    const double ratio=b/a;
    return signed_result<T>(a*::sqrt(1.0+ratio*ratio),false);
}
template<class T> T power(T base,T exponent) noexcept {
    const auto xb=to_bits(base),yb=to_bits(exponent);
    const auto ax=xb&~sign<T>,ay=yb&~sign<T>;
    const auto one=to_bits(T(1));
    if(!ay || xb==one) return T(1);
    if(is_nan<T>(ax)) return quiet_nan<T>(xb);
    if(is_nan<T>(ay)) return quiet_nan<T>(yb);
    const bool exponent_negative=(yb&sign<T>)!=0;
    if(ay==infinity<T>) {
        if(ax==one) return T(1);
        const bool grows=(ax>one)!=exponent_negative;
        return grows?from_bits<T>(infinity<T>):T(0);
    }
    const auto kind=integer_exponent(exponent);
    const bool negative=(xb&sign<T>) && kind.odd;
    if(!ax) {
        if(exponent_negative) {
            *cx_errno_location()=CX_ERANGE;
            return from_bits<T>(infinity<T>|(negative?sign<T>:0));
        }
        return from_bits<T>(negative?sign<T>:0);
    }
    if(ax==infinity<T>) return from_bits<T>((exponent_negative?0:infinity<T>)|(negative?sign<T>:0));
    if((xb&sign<T>) && !kind.integral) {
        *cx_errno_location()=CX_EDOM;
        return quiet_nan<T>();
    }
    if(ax==one) return negative?T(-1):T(1);
    const double x=static_cast<double>(from_bits<T>(ax));
    const double y=static_cast<double>(exponent);
    if(y==0.5) return static_cast<T>(::sqrt(x));
    if(y==-0.5) return signed_result<T>(1.0/::sqrt(x),false);
    if(kind.integral && y>=-64.0 && y<=64.0) {
        unsigned n=static_cast<unsigned>(y<0.0?-y:y);
        double factor=y<0.0?1.0/x:x;
        double result=1.0;
        while(n) {
            if(n&1u) result*=factor;
            n>>=1;
            if(n) factor*=factor;
        }
        return signed_result<T>(result,negative);
    }
    return signed_result<T>(::exp(y*::log(x)),negative);
}
}
extern "C" double hypot(double x,double y) noexcept { return length(x,y); }
extern "C" float hypotf(float x,float y) noexcept { return length(x,y); }
extern "C" double pow(double x,double y) noexcept { return power(x,y); }
extern "C" float powf(float x,float y) noexcept { return power(x,y); }
