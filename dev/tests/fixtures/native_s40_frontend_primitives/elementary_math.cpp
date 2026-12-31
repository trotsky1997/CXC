// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <cstdio>
#include <limits>
#include <cerrno>

static_assert(__is_same(decltype(std::exp(1)),double));
static_assert(__is_same(decltype(std::log(1.0f)),float));
static_assert(__is_same(decltype(std::pow(2.0f,3)),double));
static_assert(__is_same(decltype(std::pow(2.0f,3.0f)),float));
static_assert(__is_same(decltype(std::hypot(3,4.0f)),double));

struct Sample {
    unsigned op,width;
    unsigned long a,b,result;
    int error;
    unsigned reserved;
};
static_assert(sizeof(Sample)==40);
template<class T> unsigned long bits(T x) {
    if constexpr(sizeof(T)==4)return __builtin_bit_cast(unsigned,x);
    else return __builtin_bit_cast(unsigned long,x);
}
template<class T> bool emit(std::FILE* out,T x,T y) {
    for(unsigned op=0;op<17;++op) {
        errno=0;
        T result=0;
        switch(op) {
        case 0:result=std::exp(x);break;
        case 1:result=std::exp2(x);break;
        case 2:result=std::expm1(x);break;
        case 3:result=std::log(x);break;
        case 4:result=std::log2(x);break;
        case 5:result=std::log1p(x);break;
        case 6:result=std::sinh(x);break;
        case 7:result=std::cosh(x);break;
        case 8:result=std::tanh(x);break;
        case 9:result=std::hypot(x,y);break;
        case 10:result=std::pow(x,y);break;
        case 11:result=std::nextafter(x,y);break;
        case 12:result=std::logb(x);break;
        case 13:result=std::erf(x);break;
        case 14:result=std::erfc(x);break;
        case 15:result=std::sin(x);break;
        case 16:result=std::cos(x);break;
        }
        Sample sample{op,sizeof(T),bits(x),bits(y),bits(result),errno,0};
        if (std::fwrite(&sample,sizeof(sample),1,out)!=1)return false;
    }
    return true;
}
template<class T> bool sweep(std::FILE* out) {
    using limits=std::numeric_limits<T>;
    const T inf=limits::infinity(),nan=limits::quiet_NaN();
    const T tiny=limits::denorm_min(),normal=limits::min(),eps=limits::epsilon();
    const T edges[]={T(0),-T(0),tiny,-tiny,normal-tiny,-normal+tiny,normal,-normal,normal+tiny,
        eps,-eps,eps/T(2),-eps/T(2),T(1)-eps/T(2),T(1),T(1)+eps,
        T(-1)+eps/T(2),T(-1),T(-1)-eps,T(0.5),T(-0.5),T(0.25),T(-0.25),T(2),T(-2),
        T(0x1p-50),T(-0x1p-50),T(0x1p-28),T(-0x1p-28),T(0x1p-12),T(-0x1p-12),
        T(-1075),T(-1074),T(-1022),T(-745),T(-710),T(-150),T(-149),T(-126),
        T(88.7),T(89),T(90),T(128),T(709.7),T(710),T(711),T(1023),T(1024),
        limits::max(),-limits::max(),inf,-inf,nan};
    for(T x:edges)if(!emit(out,x,T(3))||!emit(out,x,T(0.5)))return false;
    for(T y:edges)if(!emit(out,T(-0.0),y)||!emit(out,T(-1),y))return false;
    for(int i=-176;i<=176;++i) {
        const T x=static_cast<T>(i)/T(17);
        const T y=static_cast<T>(i+4)/T(23);
        if(!emit(out,x,y)||!emit(out,x*T(72),T(-3)))return false;
    }
    for(int k=limits::min_exponent-limits::digits;k<limits::max_exponent;k+=11) {
        T x=std::ldexp(T(1),k);
        if(!emit(out,x,x)||!emit(out,-x,T(-1)))return false;
    }
    return true;
}
int main(int argc,char** argv) {
    if(argc!=2)return 1;
    if(std::ceil(-1.75)!=-1.0||std::round(-1.5f)!=-2.0f||std::round(1.5)!=2.0)return 2;
    if(std::pow(2.0f,3)!=8.0||std::hypot(3,4.0f)!=5.0||std::log(1)!=0)return 3;
    std::FILE* file=std::fopen(argv[1],"wb");
    if(!file)return 4;
    bool ok=sweep<float>(file)&&sweep<double>(file);
    if(std::fclose(file)!=0||!ok)return 5;
    return 42;
}
