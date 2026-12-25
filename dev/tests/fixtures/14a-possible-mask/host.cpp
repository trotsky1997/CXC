// SPDX-License-Identifier: Apache-2.0
#include <climits>
#include <cstdio>
extern "C" unsigned keep_shift(unsigned);
extern "C" unsigned clear_shift(unsigned);
extern "C" unsigned partial_shift(unsigned);
extern "C" unsigned keep_zext(unsigned short);
extern "C" unsigned clear_zext(unsigned short);
extern "C" unsigned sign_control(short);
extern "C" unsigned long long keep_shift64(unsigned long long);
extern "C" unsigned long long clear_shift64(unsigned long long);
int main()
{
    static_assert(UINT_MAX == 4294967295u && USHRT_MAX == 65535u);
    static_assert(SHRT_MIN == -32768 && SHRT_MAX == 32767);
    static_assert(ULLONG_MAX == 18446744073709551615ull);
    struct Case { unsigned x,kept,partial; };
    const Case cases[] = {
        {0u,0u,0u}, {1u,16u,16u}, {15u,240u,240u}, {16u,256u,0u},
        {17u,272u,16u}, {2147483648u,0u,0u},
        {4294967295u,4294967280u,240u}
    };
    for (auto c : cases)
        if (keep_shift(c.x)!=c.kept || clear_shift(c.x)!=0u || partial_shift(c.x)!=c.partial) {
            std::fprintf(stderr,"shift mask mismatch\n"); return 1;
        }
    const unsigned short small[] = {0u,1u,32768u,65535u};
    for (auto x : small)
        if (keep_zext(x)!=x || clear_zext(x)!=0u) {
            std::fprintf(stderr,"zero extension mask mismatch\n"); return 1;
        }
    if (sign_control(0)!=0u || sign_control(32767)!=0u ||
        sign_control(-1)!=4294901760u || sign_control(-32768)!=4294901760u) {
        std::fprintf(stderr,"signed extension control mismatch\n"); return 1;
    }
    struct Wide { unsigned long long x, want; };
    const Wide wide[]={{0ull,0ull},{1ull,256ull},{255ull,65280ull},
        {9223372036854775808ull,0ull},{18446744073709551615ull,18446744073709551360ull}};
    for (auto c : wide)
        if (keep_shift64(c.x)!=c.want || clear_shift64(c.x)!=0ull) {
            std::fprintf(stderr,"64-bit mask mismatch\n"); return 1;
        }
}
