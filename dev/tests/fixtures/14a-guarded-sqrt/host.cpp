// SPDX-License-Identifier: Apache-2.0
#include <bit>
#include <cstdint>
#include <cerrno>
#include <cmath>
extern "C" double guarded_root(double);
extern "C" float guarded_root32(float);
extern "C" double known_root(double);
int main() {
    // The tested Linux libm profile is required to report domain errors via errno.
    if(!(math_errhandling&MATH_ERRNO))return 1;
    const double inf=std::bit_cast<double>(0x7ff0000000000000ull);
    const double qnan=std::bit_cast<double>(0x7ff8000000000021ull);
    struct Case { double in,want; };
    const Case cases[]={{0.,0.},{1.,1.},{4.,2.},{81.,9.},{inf,inf}};
    for(auto c:cases) {
        errno=EBUSY;
        if(guarded_root(c.in)!=c.want || errno!=EBUSY)return 2;
        errno=EBUSY;
        if(known_root(c.in)!=c.want || errno!=EBUSY)return 3;
    }
    errno=0;
    if(!std::isnan(guarded_root(-4.))||errno!=EDOM)return 4;
    errno=EBUSY;
    if(known_root(-4.)!=77.||errno!=EBUSY)return 5;
    errno=EBUSY;
    if(std::bit_cast<std::uint64_t>(guarded_root(-0.))!=0x8000000000000000ull||
       errno!=EBUSY)return 6;
    errno=EBUSY;
    if(std::bit_cast<std::uint64_t>(known_root(-0.))!=0x8000000000000000ull||
       errno!=EBUSY)return 7;
    errno=EBUSY;
    if(!std::isnan(guarded_root(qnan))||errno!=EBUSY)return 8;
    errno=EBUSY;
    if(known_root(qnan)!=77.||errno!=EBUSY)return 9;
    errno=0;
    if(!std::isnan(guarded_root32(-4.f))||errno!=EDOM)return 10;
    errno=EBUSY;
    if(guarded_root32(16.f)!=4.f||errno!=EBUSY)return 11;
    errno=EBUSY;
    if(std::bit_cast<std::uint32_t>(guarded_root32(-0.f))!=0x80000000u||
       errno!=EBUSY)return 12;
}
