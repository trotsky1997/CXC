#include <cstdlib>
#include <stdlib.h>
#include <cmath>
#include <math.h>
#include <complex>
#include <limits>
#include <type_traits>
static_assert(__cpp_lib_constexpr_cmath>=202306 && __cpp_lib_constexpr_complex>=202306);
static_assert(std::div(-11,3).quot==-3);
static_assert(std::div(-11L,3L).rem==-2);
static_assert(std::div(-11LL,3LL).quot==-3);
static_assert(std::lldiv(9,2).rem==1 && std::ldiv(9,2).rem==1);
static_assert(std::hypot(3.,4.,12.)==13.);
static_assert(std::lgamma(-0.5)>1 && std::lgamma(0.5f)>0);
static_assert(std::nextafter(1.L,2.L)>1.);
static_assert(std::nextafter(__builtin_huge_val(),1.)==__DBL_MAX__);
static_assert(std::is_same_v<decltype(std::fminimum(1,2.f)),double>);
template<class T> constexpr bool real_math() {
    using L=std::numeric_limits<T>;
    T n=L::quiet_NaN(), out=0.;
    int e=0;
    if (std::frexp(T(6),&e)!=T(.75) || e!=3) return false;
    if (std::modf(T(-1.5),&out)!=T(-.5) || out!=-1) return false;
    if (std::remquo(T(5),T(2),&e)!=T(1) || e!=2) return false;
    if (std::nextup(T(-0.))!=L::denorm_min() || std::nextdown(T(0))!=-L::denorm_min()) return false;
    if (std::nextup(T(-1))<=-1 || std::nextdown(T(-1))>=-1) return false;
    if (std::nextdown(L::infinity())!=L::max() || std::nextup(-L::infinity())!=-L::max()) return false;
    if (!std::signbit(std::fminimum(T(-0.),T(0))) || std::signbit(std::fmaximum(T(0),T(-0.)))) return false;
    return std::isnan(std::fmaximum(n,T(1))) && std::isnan(std::fminimum(T(2),n))
        && std::fmaximum_num(T(-1),n)==-1 && std::fminimum_num(n,T(1))==1
        && std::isnan(std::nextdown(n)) && std::isnan(std::fminimum_num(n,n));
}
static_assert(real_math<double>() && real_math<long double>() && real_math<float>());
template<class F> constexpr bool c_ops() {
    using C=std::complex<F>;
    C z{F(1),F(1)};
    return std::abs(z)>1.41 && std::arg(z)>0 && std::real(std::exp(z))>1
      && std::imag(std::pow(z,2))==2 && std::abs(std::pow(z,F(2))-C(0,2))<1e-5
      && std::abs(std::sqrt(C(3,4))-C(2,1))<1e-5 && std::real(std::proj(z))==1;
}
static_assert(c_ops<float>() && c_ops<double>() && c_ops<long double>());
int main() {return !(real_math<double>() && c_ops<double>());}
