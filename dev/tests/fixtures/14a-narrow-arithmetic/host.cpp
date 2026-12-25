// SPDX-License-Identifier: Apache-2.0
#include <climits>
#include <cstdio>
extern "C" unsigned narrow_add(unsigned,unsigned);
extern "C" unsigned narrow_sub(unsigned,unsigned);
extern "C" unsigned narrow_mul(unsigned,unsigned);
extern "C" unsigned narrow_const(unsigned);
extern "C" unsigned narrow_wide(unsigned long long,unsigned);
extern "C" unsigned narrow_shift(unsigned);
int main()
{
    static_assert(UINT_MAX == 4294967295u);
    static_assert(ULLONG_MAX == 18446744073709551615ull);
    struct Case { unsigned x,y,sum,difference,product,increment; };
    const Case cases[] = {
        {0u,0u,0u,0u,0u,1u},
        {0u,1u,1u,4294967295u,0u,1u},
        {1u,4294967295u,0u,2u,4294967295u,2u},
        {4294967295u,4294967295u,4294967294u,0u,1u,0u},
        {2147483648u,2u,2147483650u,2147483646u,0u,2147483649u},
        {65536u,65536u,131072u,0u,0u,65537u},
        {65537u,65537u,131074u,0u,131073u,65538u}
    };
    for (auto c : cases)
        if (narrow_add(c.x,c.y)!=c.sum || narrow_sub(c.x,c.y)!=c.difference ||
            narrow_mul(c.x,c.y)!=c.product || narrow_const(c.x)!=c.increment ||
            narrow_shift(c.x)!=0u) {
            std::fprintf(stderr,"narrow mismatch for %u,%u\n",c.x,c.y); return 1;
        }
    struct Wide { unsigned long long x; unsigned y,want; };
    const Wide wide[]={{0ull,2u,0u},{4294967297ull,3u,3u},
        {18446744073709551615ull,2u,4294967294u}};
    for (auto c : wide)
        if (narrow_wide(c.x,c.y)!=c.want) {
            std::fprintf(stderr,"wide control mismatch\n"); return 1;
        }
}
