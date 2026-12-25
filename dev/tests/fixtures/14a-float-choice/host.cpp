// SPDX-License-Identifier: Apache-2.0
#include <bit>
#include <cstdint>
extern "C" double strict_min(double,double);
extern "C" double strict_max(double,double);
extern "C" double inclusive_min(double,double);
extern "C" float strict_min32(float,float);
int main()
{
    constexpr std::uint64_t pz=0x0000000000000000ull,nz=0x8000000000000000ull;
    constexpr std::uint64_t p1=0x3ff0000000000000ull,n1=0xbff0000000000000ull;
    constexpr std::uint64_t pinf=0x7ff0000000000000ull,ninf=0xfff0000000000000ull;
    constexpr std::uint64_t nan1=0x7ff8000000000011ull,nan2=0x7ff8000000000022ull;
    struct Case { std::uint64_t a,b,min,max,inc; };
    const Case cases[]={
        {p1,n1,n1,p1,n1},{n1,p1,n1,p1,n1},{p1,p1,p1,p1,p1},
        {pz,nz,nz,nz,pz},{nz,pz,pz,pz,nz},{pinf,ninf,ninf,pinf,ninf},
        {ninf,pinf,ninf,pinf,ninf},{nan1,p1,p1,p1,p1},
        {p1,nan2,nan2,nan2,nan2},{nan1,nan2,nan2,nan2,nan2}
    };
    for(auto c:cases) {
        double a=std::bit_cast<double>(c.a),b=std::bit_cast<double>(c.b);
        if(std::bit_cast<std::uint64_t>(strict_min(a,b))!=c.min ||
           std::bit_cast<std::uint64_t>(strict_max(a,b))!=c.max ||
           std::bit_cast<std::uint64_t>(inclusive_min(a,b))!=c.inc)return 1;
    }
    struct Small { std::uint32_t a,b,want; };
    const Small small[]={{0x3f800000u,0xbf800000u,0xbf800000u},
        {0u,0x80000000u,0x80000000u},{0x80000000u,0u,0u},
        {0x7fc00011u,0x3f800000u,0x3f800000u},
        {0x3f800000u,0x7fc00022u,0x7fc00022u},
        {0x7fc00011u,0x7fc00022u,0x7fc00022u}};
    for(auto c:small)
        if(std::bit_cast<std::uint32_t>(strict_min32(std::bit_cast<float>(c.a),
                std::bit_cast<float>(c.b)))!=c.want)return 2;
}
