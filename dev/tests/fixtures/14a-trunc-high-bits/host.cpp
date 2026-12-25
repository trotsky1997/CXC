// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned short drop_high_or(unsigned);
extern "C" unsigned short drop_high_xor(unsigned);
extern "C" unsigned drop_high_chain(unsigned long long);
extern "C" unsigned short keep_low_or(unsigned);
extern "C" unsigned short keep_low_xor(unsigned);
extern "C" unsigned widened_control(unsigned);
int main() {
    struct Case { unsigned x; unsigned short low,orr,xorr; };
    const Case cases[]={{0u,0u,16u,7u},{1u,1u,17u,6u},{7u,7u,23u,0u},
        {16u,16u,16u,23u},{0xabcd1234u,0x1234u,0x1234u,0x1233u},
        {0xffffffffu,65535u,65535u,65528u},{0x80000000u,0u,16u,7u}};
    for(auto c:cases) if(drop_high_or(c.x)!=c.low||drop_high_xor(c.x)!=c.low||
        keep_low_or(c.x)!=c.orr||keep_low_xor(c.x)!=c.xorr||widened_control(c.x)!=c.low)return 1;
    struct Wide {unsigned long long x; unsigned want;};
    const Wide wide[]={{0ull,0u},{0x123456789abcdef0ull,0x9abcdef0u},
        {0xffffffffffffffffull,0xffffffffu},{0x8000000000000000ull,0u},
        {0xaaaaaaaa55555555ull,0x55555555u}};
    for(auto c:wide)if(drop_high_chain(c.x)!=c.want)return 2;
}
