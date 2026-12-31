// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <cstdio>
#include <cerrno>
#include <limits>

static_assert(__is_same(decltype(std::sin(1)),double));
static_assert(__is_same(decltype(std::cos(0.0f)),float));
static_assert(__is_same(decltype(std::cos(1.0L)),long double));
struct Row {
    unsigned long magnitude[3];
    unsigned short tag[3];
    unsigned short reserved;
};
static_assert(sizeof(Row)==32);
bool emit(std::FILE* file,long double x) {
    errno=0;
    const long double values[]={x,std::sin(x),std::cos(x)};
    if(errno!=0 || !std::isfinite(values[1]) || !std::isfinite(values[2])) return false;
    Row record{};
    for (int i=0;i<3;++i) {
        const auto* p=reinterpret_cast<const unsigned char*>(&values[i]);
        __builtin_memcpy(&record.magnitude[i],p,8);
        __builtin_memcpy(&record.tag[i],p+8,2);
    }
    return std::fwrite(&record,sizeof(record),1,file)==1;
}
int main(int argc,char** argv) {
    if(argc!=2)return 1;
    using Numbers=std::numeric_limits<long double>;
    errno=0;
    if(!std::isnan(std::sin(Numbers::infinity()))||errno!=EDOM)return 2;
    errno=0;
    if(!std::isnan(std::cosl(-Numbers::infinity()))||errno!=EDOM)return 3;
    errno=0;
    if(!std::isnan(std::sinl(Numbers::quiet_NaN())) || errno)return 4;
    constexpr long double half=0x1.921fb54442d1846ap0L;
    const long double edges[]={0.0L,-0.0L,Numbers::denorm_min(),Numbers::min(),Numbers::max(),
        0.75L-0x1p-64L,0.75L,0.75L+0x1p-64L,0.5L,1.0L,half-0x1p-63L,half,half+0x1p-63L,
        2*half,3*half,0x1p20L,0x1p63L,0x1p63L+1,0x1p63L+2,0x1p64L-1,0x1p-34L,0x1p-35L};
    auto* file=std::fopen(argv[1],"wb");
    if(!file)return 5;
    for(auto x:edges)if(!emit(file,x)||!emit(file,-x))return 6;
    for(int i=0;i<16384;i+=113) {
        const auto x=std::ldexp(0x1.3779b97f4a7c15eep0L,i);
        if(!emit(file,x)||!emit(file,-x))return 7;
    }
    if(std::fclose(file))return 8;
    return 42;
}
