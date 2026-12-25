// SPDX-License-Identifier: Apache-2.0
#include <bit>
#include <cstdint>
#include <cerrno>
extern "C" double abs64_value(double);
extern "C" float abs32_value(float);
extern "C" int abs32_integer(int);
extern "C" long long abs64_integer(long long);
int main() {
    struct Wide { std::uint64_t in,want; };
    const Wide wide[]={
        {0ull,0ull},{0x8000000000000000ull,0ull},
        {0x3ff0000000000000ull,0x3ff0000000000000ull},
        {0xbff0000000000000ull,0x3ff0000000000000ull},
        {0xfff0000000000000ull,0x7ff0000000000000ull},
        {0x7ff0000000000000ull,0x7ff0000000000000ull},
        {0xfff8000000000011ull,0x7ff8000000000011ull},
        {0x7ff8000000000022ull,0x7ff8000000000022ull},
        {0x8000000000000001ull,1ull}
    };
    for(auto c:wide) {
        errno=EBUSY;
        if(std::bit_cast<std::uint64_t>(abs64_value(std::bit_cast<double>(c.in)))!=c.want||
            errno!=EBUSY)return 1;
    }
    struct Small { std::uint32_t in,want; };
    const Small small[]={{0u,0u},{0x80000000u,0u},{0xbf800000u,0x3f800000u},
        {0xff800000u,0x7f800000u},{0xffc00112u,0x7fc00112u},{0x7fc00123u,0x7fc00123u},
        {0x80000001u,1u}};
    for(auto c:small) {
        errno=EBUSY;
        if(std::bit_cast<std::uint32_t>(abs32_value(std::bit_cast<float>(c.in)))!=c.want||
            errno!=EBUSY)return 2;
    }
    struct Int {int in,want;};
    const Int ints[]={{0,0},{1,1},{-1,1},{2147483647,2147483647},{-2147483647,2147483647}};
    for(auto c:ints)if(abs32_integer(c.in)!=c.want)return 3;
    struct Long {long long in,want;};
    const Long longs[]={{0,0},{1,1},{-1,1},{9223372036854775807ll,9223372036854775807ll},
        {-9223372036854775807ll,9223372036854775807ll}};
    for(auto c:longs)if(abs64_integer(c.in)!=c.want)return 4;
}
