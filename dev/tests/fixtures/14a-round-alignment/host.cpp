// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned ceil16(unsigned);
extern "C" unsigned long long ceil256(unsigned long long);
extern "C" unsigned ceil16_existing(unsigned);
extern "C" unsigned ceil15_control(unsigned);
extern "C" unsigned mismatch_divisor(unsigned);
extern "C" unsigned mismatch_input(unsigned,unsigned);
extern "C" unsigned ceil16_mask(unsigned);
int main() {
    struct Case { unsigned x,want,other; };
    const Case cases[]={{0u,0u,0u},{1u,16u,15u},{15u,16u,15u},{16u,16u,30u},
        {17u,32u,30u},{4294967280u,4294967280u,4294967280u},
        {4294967281u,0u,4294967295u},{4294967295u,0u,4294967295u}};
    for(auto c:cases) if(ceil16(c.x)!=c.want||ceil16_existing(c.x)!=c.want||
        ceil15_control(c.x)!=c.other||ceil16_mask(c.x)!=c.want)return 1;
    // A nearby wrong divisor and a different remainder input must not fold.
    if(mismatch_divisor(8u)!=0u||mismatch_divisor(9u)!=16u||
        mismatch_divisor(24u)!=16u||mismatch_divisor(4294967295u)!=0u)return 3;
    if(mismatch_input(16u,1u)!=32u||mismatch_input(17u,0u)!=16u||
        mismatch_input(0u,15u)!=16u)return 4;
    struct Wide { unsigned long long x,want; };
    const Wide wide[]={{0ull,0ull},{1ull,256ull},{255ull,256ull},{256ull,256ull},
        {257ull,512ull},{18446744073709551360ull,18446744073709551360ull},
        {18446744073709551361ull,0ull},{18446744073709551615ull,0ull}};
    for(auto c:wide)if(ceil256(c.x)!=c.want)return 2;
}
