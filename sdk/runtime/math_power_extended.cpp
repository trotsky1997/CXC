// SPDX-License-Identifier: Apache-2.0
#include "cx/math_power_extended.hpp"
#define CX_RT_PRIVATE_MATH 1
#include "cx/math_binary.hpp"
#undef CX_RT_PRIVATE_MATH
#include "cx/errno.hpp"

namespace {
using namespace cx::detail::math;
static_assert(__LDBL_MANT_DIG__==64 && __LDBL_MAX_EXP__==16384 && sizeof(long double)==16);
using Real=long double;
constexpr unsigned bias=16383;
constexpr u64 unit=0x8000000000000000ull;

struct Parts { u64 significand; unsigned short tag; };
Parts parts(Real x) noexcept {
    Parts p{};
    const auto* source=reinterpret_cast<const unsigned char*>(&x);
    __builtin_memcpy(&p.significand,source,8);
    __builtin_memcpy(&p.tag,source+8,2);
    return p;
}
Real make(u64 significand,unsigned short tag) noexcept {
    Real x=0;
    auto* bytes=reinterpret_cast<unsigned char*>(&x);
    __builtin_memcpy(bytes,&significand,8);
    __builtin_memcpy(bytes+8,&tag,2);
    return x;
}
Real limit(bool overflow,unsigned short sign,bool report) noexcept {
    if (report) *cx_errno_location()=CX_ERANGE;
    return overflow ? make(unit,sign|0x7fff) : make(0,sign);
}

// Compensated x87 arithmetic for y*log(x) and subtraction of k*log(2).
// The split products operate only on normalized small arguments and
// exponents below 2^80. No extended-range intermediate is required.
struct Pair { Real high; Real low; };
Pair sum(Real a,Real b) noexcept {
    const Real x=a+b;
    const Real t=x-a;
    return {x,(a-(x-t))+(b-t)};
}
Pair split(Real a) noexcept {
    const Real s=4294967297.0L*a;
    const Real h=s-(s-a);
    return {h,a-h};
}
Pair add(Pair a,Pair b) noexcept {
    const auto s=sum(a.high,b.high);
    return sum(s.high,s.low+(a.low+b.low));
}
Pair multiply(Pair a,Pair b) noexcept {
    const auto x=split(a.high),y=split(b.high);
    const Real p=a.high*b.high;
    const Real err=((x.high*y.high-p)+x.high*y.low+x.low*y.high)+x.low*y.low;
    return sum(p,err+(a.high*b.low+a.low*b.high));
}
Pair divide(Pair a,Pair b) noexcept {
    const Real q=a.high/b.high;
    const auto rem=add(a,multiply({-q,0},b));
    return sum(q,(rem.high+rem.low)/b.high);
}
constexpr Pair ln2{0xb17217f7d1cf79acp-64L,-1.14583527267987328109352998619661203910e-20L};

Pair logarithm(Parts x) noexcept {
    int e=x.tag ? int(x.tag)-int(bias) : 1-int(bias);
    while (!(x.significand & unit)) { x.significand<<=1; --e; }
    Real m=make(x.significand,bias);
    if (m>1.41421356237309504880168872420969808L) { m*=0.5L; ++e; }
    // log(m)=2*atanh((m-1)/(m+1)). Here |z| < 0.172 and the
    // numerator is exact. Retain the rounding error in m+1.
    const auto z=divide({m-1,0},sum(m,1));
    const auto square=multiply(z,z);
    Pair series{};
    for (int i=47;i>0;i-=2)
        series=add(divide({1,0},{Real(i),0}),multiply(square,series));
    const auto tail=multiply({2*z.high,2*z.low},series);
    return add(multiply({Real(e),0},ln2),tail);
}
Real exponential(Pair x,unsigned short sign) noexcept {
    if (x.high>11500) return limit(true,sign,true);
    if (x.high< -11500) return limit(false,sign,true);
    const int k=static_cast<int>(x.high/ln2.high+(x.high<0 ? -0.5L : 0.5L));
    const auto r=add(x,multiply({-Real(k),0},ln2));
    // |r| < 0.347. Keep the low component for subnormal halfway cases.
    Pair y{1,0};
    for (int n=24;n>=1;--n) y=add({1,0},divide(multiply(y,r),{Real(n),0}));
    const auto bits=parts(y.high);
    const int exponent=int(bits.tag)+k;
    if (exponent>=0x7fff) return limit(true,sign,true);
    if (exponent>0) return make(bits.significand,sign|exponent);
    *cx_errno_location()=CX_ERANGE;
    const unsigned shift=1-exponent;
    if (shift>64) return make(0,sign);
    u64 keep=shift==64 ? 0 : bits.significand>>shift;
    const u64 discarded=shift==64 ? bits.significand : bits.significand&((u64(1)<<shift)-1);
    const u64 halfway=u64(1)<<(shift-1);
    if (discarded>halfway || (discarded==halfway && (y.low>0 || (y.low==0 && (keep&1))))) ++keep;
    return make(keep,sign|(keep==unit ? 1 : 0));
}
}

extern "C" long double cx_native_powl(long double base,long double exponent) noexcept {
    auto x=parts(base),y=parts(exponent);
    const bool negative_base=(x.tag&0x8000)!=0;
    const bool negative_exponent=(y.tag&0x8000)!=0;
    x.tag&=0x7fff;
    y.tag&=0x7fff;
    const bool one=x.tag==bias && x.significand==unit;
    if ((!y.tag && !y.significand) || (one && !negative_base)) return 1;
    if (x.tag==0x7fff && x.significand!=unit) return base+base;
    if (y.tag==0x7fff && y.significand!=unit) return exponent+exponent;
    const bool larger=x.tag>=bias && !one;
    if (y.tag==0x7fff) return one ? 1.0L : limit(larger!=negative_exponent,0,false);

    bool integer=false,odd=false;
    if (y.tag>=bias+64) integer=true;
    else if (y.tag>=bias) {
        const unsigned shift=bias+63-y.tag;
        integer=!(y.significand&((u64(1)<<shift)-1));
        odd=integer && ((y.significand>>shift)&1);
    }
    const unsigned short sign=negative_base && odd ? 0x8000 : 0;
    if (!x.tag && !x.significand) return limit(negative_exponent,sign,negative_exponent);
    if (x.tag==0x7fff) return limit(!negative_exponent,sign,false);
    if (negative_base && !integer) {
        *cx_errno_location()=CX_EDOM;
        return make(unit|(unit>>1),0x7fff);
    }
    if (one) return sign ? -1.0L : 1.0L;
    if (exponent==1.0L) return base;
    // Even the closest different magnitude to 1 is at least 2^-64
    // away. Conversely, every finite |log(x)| is smaller than 2^14.
    if (y.tag>=bias+80) return limit(larger!=negative_exponent,0,true);
    if (y.tag<bias-80) return 1;
    return exponential(multiply({exponent,0},logarithm(x)),sign);
}
