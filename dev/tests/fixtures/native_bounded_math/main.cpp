#include <cmath>
#include <limits>
#include <cx/native_bounded_sine.hpp>
using std::numeric_limits;
static_assert(std::isnan(numeric_limits<float>::quiet_NaN()));
static_assert(std::isinf(numeric_limits<double>::infinity()));
static_assert(std::signbit(-0.0f));
static_assert(!std::isfinite(numeric_limits<long double>::infinity()));
static_assert(std::isnan(numeric_limits<long double>::quiet_NaN()));
static_assert(std::signbit(-0.0L));
static_assert(std::isnormal(numeric_limits<double>::min())&&!std::isnormal(numeric_limits<double>::denorm_min()));
template<class T> bool classes(T zero,T negzero,T normal,T tiny,T inf,T nan,T signaling) {
    return std::isfinite(zero)&&std::isfinite(negzero)&&!std::signbit(zero)&&std::signbit(negzero)&&
        std::isnormal(normal)&&std::isfinite(tiny)&&!std::isnormal(tiny)&&
        std::isinf(inf)&&std::isinf(-inf)&&!std::isfinite(inf)&&std::signbit(-inf)&&
        std::isnan(nan)&&std::isnan(signaling)&&!std::isfinite(nan)&&!std::isinf(nan)&&!std::isnormal(nan);
}
bool check(long double x,long double ref,unsigned int fbits,unsigned long dbits,int& fcount,int& dcount) {
    float f=0;double d=0;long double l=0;
    if(!cx::rt::try_sine(static_cast<float>(x),f)||!cx::rt::try_sine(static_cast<double>(x),d)||
       !cx::rt::try_sine(x,l))return false;
    long double ef=static_cast<long double>(f)-ref,ed=static_cast<long double>(d)-ref,el=l-ref;
    if(ef<0)ef=-ef;if(ed<0)ed=-ed;if(el<0)el=-el;
    if(ef>cx::rt::sine_float_absolute_error||ed>cx::rt::sine_double_absolute_error||
       el>cx::rt::sine_extended_absolute_error)return false;
    if(cx::rt::try_constant_sine(static_cast<float>(x),f)) {
        if(__builtin_bit_cast(unsigned int,f)!=fbits)return false;
        ++fcount;
    }
    if(cx::rt::try_constant_sine(static_cast<double>(x),d)) {
        if(__builtin_bit_cast(unsigned long,d)!=dbits)return false;
        ++dcount;
    }
    return true;
}
int main() {
    if(!classes(0.0f,-0.0f,1.0f,numeric_limits<float>::denorm_min(),numeric_limits<float>::infinity(),numeric_limits<float>::quiet_NaN(),numeric_limits<float>::signaling_NaN()))return 1;
    if(!classes(0.0,-0.0,1.0,numeric_limits<double>::denorm_min(),numeric_limits<double>::infinity(),numeric_limits<double>::quiet_NaN(),numeric_limits<double>::signaling_NaN()))return 2;
    if(!classes(0.0L,-0.0L,1.0L,numeric_limits<long double>::denorm_min(),numeric_limits<long double>::infinity(),numeric_limits<long double>::quiet_NaN(),numeric_limits<long double>::signaling_NaN()))return 3;
    int fcount=0,dcount=0;
#define CX_SINE_CASE(x,ref,fb,db) if(!check(x,ref,fb,db,fcount,dcount))return 4;
#include "reference_cases.hpp"
#undef CX_SINE_CASE
    if(fcount!=12||dcount<6)return 5;
    float f=42;double d=42;long double l=42;
    if(cx::rt::try_sine(1048577.0f,f)||f!=42||
       cx::rt::try_sine(numeric_limits<double>::infinity(),d)||d!=42||
       cx::rt::try_sine(numeric_limits<long double>::quiet_NaN(),l)||l!=42)return 6;
    if(cx::rt::try_constant_sine(0x1p-28,d)||d!=42||
       cx::rt::try_constant_sine(0.5L,l)||l!=42)return 7;
    if(!cx::rt::try_constant_sine(-0.0f,f)||!std::signbit(f)||
       !cx::rt::try_constant_sine(-0.0,d)||!std::signbit(d)||
       !cx::rt::try_constant_sine(-0.0L,l)||!std::signbit(l))return 8;
    if(!cx::rt::try_constant_sine(0x1p-15f,f)||f!=0x1p-15f||
       !cx::rt::try_constant_sine(0x1p-30,d)||d!=0x1p-30||
       !cx::rt::try_constant_sine(-0x1p-35L,l)||l!=-0x1p-35L)return 9;
    if(!cx::rt::try_sine(-0.0L,l)||!std::signbit(l))return 10;
    return 42;
}
