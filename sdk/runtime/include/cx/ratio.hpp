// SPDX-License-Identifier: Apache-2.0
#pragma once
#if __STDC_HOSTED__
#error "cx/ratio.hpp requires the freestanding SDK"
#endif
#ifndef _GLIBCXX_RATIO
#define _GLIBCXX_RATIO 1
#endif
#include <type_traits>

namespace cx::ratio_detail {
using integer=__INTMAX_TYPE__;
using wide=__int128;
inline constexpr integer maximum=__INTMAX_MAX__,minimum=-maximum-1;
constexpr wide magnitude(wide value)noexcept{return value<0?-value:value;}
constexpr wide gcd(wide a,wide b)noexcept{a=magnitude(a);b=magnitude(b);while(b){auto r=a%b;a=b;b=r;}return a;}
constexpr bool fits(wide value)noexcept{return value>=wide(minimum)&&value<=wide(maximum);}
template<wide N,wide D>struct normalized {
    static_assert(D!=0,"ratio denominator is zero");
    static constexpr wide divisor=gcd(N,D);
    static constexpr wide numerator=D<0?-(N/divisor):N/divisor;
    static constexpr wide denominator=magnitude(D)/divisor;
    static_assert(fits(numerator)&&denominator>0&&fits(denominator),"reduced ratio is not representable");
    static constexpr integer num=static_cast<integer>(numerator),den=static_cast<integer>(denominator);
};
template<class A,class B,bool Subtract>struct addition:normalized<
    wide(A::num)*(B::den/gcd(A::den,B::den))+(Subtract?-wide(B::num):wide(B::num))*(A::den/gcd(A::den,B::den)),
    wide(A::den/gcd(A::den,B::den))*B::den> {};
}
namespace std {
using intmax_t=__INTMAX_TYPE__;
template<intmax_t N,intmax_t D=1>struct ratio {
    using normalized=cx::ratio_detail::normalized<cx::ratio_detail::wide(N),cx::ratio_detail::wide(D)>;
    static constexpr intmax_t num=normalized::num,den=normalized::den;
    using type=ratio<num,den>;
};
template<intmax_t N,intmax_t D=1>using ratio_t=typename ratio<N,D>::type;
template<class A,class B>using ratio_add=ratio<cx::ratio_detail::addition<A,B,false>::num,cx::ratio_detail::addition<A,B,false>::den>;
template<class A,class B>using ratio_subtract=ratio<cx::ratio_detail::addition<A,B,true>::num,cx::ratio_detail::addition<A,B,true>::den>;
template<class A,class B>using ratio_multiply=ratio<
    cx::ratio_detail::normalized<cx::ratio_detail::wide(A::num)*B::num,cx::ratio_detail::wide(A::den)*B::den>::num,
    cx::ratio_detail::normalized<cx::ratio_detail::wide(A::num)*B::num,cx::ratio_detail::wide(A::den)*B::den>::den>;
template<class A,class B>using ratio_divide=ratio<
    cx::ratio_detail::normalized<cx::ratio_detail::wide(A::num)*B::den,cx::ratio_detail::wide(A::den)*B::num>::num,
    cx::ratio_detail::normalized<cx::ratio_detail::wide(A::num)*B::den,cx::ratio_detail::wide(A::den)*B::num>::den>;
template<class A,class B>struct ratio_equal:bool_constant<A::num==B::num&&A::den==B::den> {};
template<class A,class B>struct ratio_not_equal:bool_constant<!ratio_equal<A,B>::value> {};
template<class A,class B>struct ratio_less:bool_constant<cx::ratio_detail::wide(A::num)*B::den<cx::ratio_detail::wide(B::num)*A::den> {};
template<class A,class B>struct ratio_less_equal:bool_constant<!ratio_less<B,A>::value> {};
template<class A,class B>struct ratio_greater:ratio_less<B,A> {};
template<class A,class B>struct ratio_greater_equal:ratio_less_equal<B,A> {};
template<class A,class B>inline constexpr bool ratio_equal_v=ratio_equal<A,B>::value;
template<class A,class B>inline constexpr bool ratio_not_equal_v=ratio_not_equal<A,B>::value;
template<class A,class B>inline constexpr bool ratio_less_v=ratio_less<A,B>::value;
template<class A,class B>inline constexpr bool ratio_less_equal_v=ratio_less_equal<A,B>::value;
template<class A,class B>inline constexpr bool ratio_greater_v=ratio_greater<A,B>::value;
template<class A,class B>inline constexpr bool ratio_greater_equal_v=ratio_greater_equal<A,B>::value;

// These type helpers are consumed by the bundled duration declarations.
// Public ratio arithmetic above remains the source of normalized results.
template<class>struct __is_ratio:false_type {};
template<intmax_t N,intmax_t D>struct __is_ratio<ratio<N,D>>:true_type {};
template<intmax_t A,intmax_t B>struct __static_gcd:integral_constant<intmax_t,static_cast<intmax_t>(cx::ratio_detail::gcd(A,B))> {};
template<class A,class B>struct __ratio_add:ratio_add<A,B>{using type=ratio_add<A,B>;};
template<class A,class B>struct __ratio_subtract:ratio_subtract<A,B>{using type=ratio_subtract<A,B>;};
template<class A,class B>struct __ratio_multiply:ratio_multiply<A,B>{using type=ratio_multiply<A,B>;};
template<class A,class B>struct __ratio_divide:ratio_divide<A,B>{using type=ratio_divide<A,B>;};

using atto=ratio<1,1000000000000000000LL>;using femto=ratio<1,1000000000000000LL>;
using pico=ratio<1,1000000000000LL>;using nano=ratio<1,1000000000LL>;using micro=ratio<1,1000000LL>;
using milli=ratio<1,1000>;using centi=ratio<1,100>;using deci=ratio<1,10>;
using deca=ratio<10>;using hecto=ratio<100>;using kilo=ratio<1000>;using mega=ratio<1000000LL>;
using giga=ratio<1000000000LL>;using tera=ratio<1000000000000LL>;using peta=ratio<1000000000000000LL>;
using exa=ratio<1000000000000000000LL>;
}
