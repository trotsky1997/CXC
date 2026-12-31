// SPDX-License-Identifier: Apache-2.0
#include <cmath>
#include <cstdio>
#include <cerrno>
#include <limits>

using Real=long double;
static_assert(__is_same(decltype(std::pow(0.5L,2)),Real));
static_assert(__is_same(decltype(std::pow(10.0,2.0L)),Real));
static_assert(__is_same(decltype(std::pow(0.5f,2.0f)),float));
static_assert(__is_same(decltype(std::pow(0.5f,2)),double));
struct Row {
    unsigned long magnitude[3];
    unsigned short tag[3];
    unsigned short reserved;
    int error;
    unsigned padding;
};
static_assert(sizeof(Row)==40);

bool emit(std::FILE* file,Real base,Real exponent) {
    errno=0;
    const Real values[]={base,exponent,std::pow(base,exponent)};
    Row row{};
    row.error=errno;
    for (int i=0;i<3;++i) {
        const auto* p=reinterpret_cast<const unsigned char*>(&values[i]);
        __builtin_memcpy(&row.magnitude[i],p,8);
        __builtin_memcpy(&row.tag[i],p+8,2);
    }
    return std::fwrite(&row,sizeof(row),1,file)==1;
}
int main(int argc,char** argv) {
    if (argc!=2) return 1;
    if (std::powl(2,5)!=32 || std::pow(2.0L,10)!=1024 || std::pow(10.0,0.0L)!=1) return 2;
    using Numbers=std::numeric_limits<Real>;
    const auto inf=Numbers::infinity(),nan=Numbers::quiet_NaN();
    const Real bases[]={0.0L,1.0L,0.5L,2.0L,3.0L,1.0L+0x1p-63L,1.0L-0x1p-64L,
        Numbers::denorm_min(),Numbers::min(),Numbers::max(),inf,nan};
    const Real powers[]={0.0L,1.0L,2.0L,3.0L,0.5L,1.0L/3,16383,16384,16445,16446,
        0x1p-82L,0x1p-80L,0x1p63L,0x1p63L+1,0x1p64L,0x1p80L,inf,nan};
    auto* file=std::fopen(argv[1],"wb");
    if(!file)return 3;
    for (auto x:bases) for (auto y:powers)
        if (!emit(file,x,y) || !emit(file,x,-y) || !emit(file,-x,y) || !emit(file,-x,-y)) return 4;
    for (int e=-16382;e<=16383;e+=131) {
        const auto x=std::ldexp(0x1.3779b97f4a7c15eep0L,e);
        if (!emit(file,x,0.625L) || !emit(file,x,-0.875L) || !emit(file,x,1.00003125L)) return 5;
    }
    for (int i=0;i<128;++i)
        if (!emit(file,10000.0L,(2.0L*i)/256)) return 6;
    if(std::fclose(file)) return 7;
    return 42;
}
