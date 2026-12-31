// SPDX-License-Identifier: Apache-2.0
#include <concepts>
#include <cmath>
#include <cerrno>
#include <limits>

int main() {
    static_assert(__is_same(decltype(std::ldexp(1u,-24)),double));
    static_assert(__is_same(decltype(std::abs(1.0f)),float));
    if(std::ldexp(1u,-24)!=0x1p-24 || std::ldexp(-3,4)!=-48.0) return 30;
    if(std::abs(-4)!=4 || std::abs(-9000000000L)!=9000000000L ||
       std::abs(-7000000001LL)!=7000000001LL) return 31;
    if(std::abs(-4.5f)!=4.5f || std::abs(-3.75)!=3.75 || std::abs(-1.5L)!=1.5L ||
       std::signbit(std::abs(-0.0)) || std::signbit(std::abs(-0.0L))) return 32;
    int e=0;
    if (std::sqrt(4.0f)!=2.0f || std::sqrt(81.0)!=9.0) return 1;
    errno=0;
    if (!std::isnan(std::sqrt(-4.0)) || errno!=EDOM) return 2;
    if (std::frexp(-12.0f,&e)!=-0.75f || e!=4 || std::ldexp(-0.75,4)!=-12.0) return 3;
    if (std::trunc(-3.5)!=-3.0 || std::floor(-2.25f)!=-3.0f || std::fabs(-5.5)!=5.5) return 4;
    const float tiny=std::numeric_limits<float>::denorm_min();
    if (std::trunc(-tiny)!=0 || !std::signbit(std::trunc(-tiny)) || std::floor(-tiny)!=-1 ||
        std::trunc(std::numeric_limits<double>::denorm_min())!=0) return 29;
    if (std::nearbyint(-2.5f)!=-2.0f || std::nearbyint(3.5)!=4.0) return 5;
    double ip=0;
    if (std::modf(-3.25,&ip)!=-0.25 || ip!=-3 || std::scalbn(2.0f,5)!=64.0f) return 6;
    if (!std::signbit(std::copysign(0.0,-1.0))) return 7;
    using Limits=std::numeric_limits<long double>;
    const long double inf=Limits::infinity(),nan=Limits::quiet_NaN();
    const long double small=Limits::denorm_min(),normal=Limits::min();
    if (std::frexp(-12.0L,&e)!=-0.75L || e!=4) return 8;
    if (std::frexp(small,&e)!=0.5L || e!=-16444 || std::ldexp(0.5L,e)!=small) return 9;
    if (std::frexp(normal,&e)!=0.5L || e!=-16381 || std::ldexp(0.5L,e)!=normal) return 10;
    if (std::frexp(-inf,&e)!=-inf || e!=0 || !std::isnan(std::frexp(nan,&e))) return 11;
    if (!std::signbit(std::frexp(-0.0L,&e)) || e!=0 || std::signbit(std::fabs(-0.0L))) return 12;
    if (std::copysign(0x1.0000000000000002p1000L,-0.0L)!=-0x1.0000000000000002p1000L) return 13;
    errno=0;
    if (std::ldexp(1.0L,-16445)!=small || std::ldexp(normal,-63)!=small || errno) return 14;
    if (std::ldexp(small,-1)!=0.0L || errno!=ERANGE || !std::signbit(std::ldexp(-small,-1))) return 15;
    if (std::ldexp(1.5L,-16446)!=small || std::ldexp(5.0L,-16446)!=2*small ||
        std::ldexp(7.0L,-16446)!=4*small) return 16;
    if (std::ldexp(0x1.fffffffffffffffep0L,-16383)!=normal) return 17;
    errno=0;
    if (std::ldexp(-1.0L,2147483647)!=-inf || errno!=ERANGE) return 18;
    if (std::ldexp(-1.0L,-2147483647-1)!=0 || !std::signbit(std::ldexp(-1.0L,-2147483647-1))) return 19;
    if (std::ldexp(inf,-10)!=inf || !std::isnan(std::ldexp(nan,20)) || !std::signbit(std::ldexp(-0.0L,8))) return 20;
    if (std::floor(-1.5L)!=-2 || std::floor(-small)!=-1 || std::trunc(-1.5L)!=-1) return 21;
    if (!std::signbit(std::trunc(-small)) || !std::signbit(std::nearbyint(-0.5L))) return 22;
    if (std::nearbyint(-1.5L)!=-2 || std::nearbyint(2.5L)!=2 || std::nearbyint(3.5L)!=4 ||
        std::nearbyint(0.75L)!=1 || std::nearbyint(-2.75L)!=-3) return 23;
    if (std::nearbyint(0x1.fffffffffffffffep62L)!=0x1p63L ||
        std::floor(-0x1.fffffffffffffffep62L)!=-0x1p63L ||
        std::trunc(0x1.fffffffffffffffep62L)!=0x1.fffffffffffffffcp62L) return 24;
    if (std::fmax(nan,2.0L)!=2 || std::fmin(2.0L,nan)!=2 || !std::isnan(std::fmax(nan,nan))) return 25;
    if (std::signbit(std::fmax(0.0L,-0.0L)) || !std::signbit(std::fmin(0.0L,-0.0L))) return 26;
    if (std::fmin(1.0L,-1.0L)!=-1 || std::fmax(-inf,inf)!=inf) return 27;
    for (int i=-16440;i<=16384;i+=17) {
        const long double x=std::ldexp(-0.75L,i);
        if (std::frexp(x,&e)!=-0.75L || e!=i) return 28;
    }
    return 42;
}
