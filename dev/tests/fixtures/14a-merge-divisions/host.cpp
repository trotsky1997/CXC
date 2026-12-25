// SPDX-License-Identifier: Apache-2.0
extern "C" int merged_signed(int);
extern "C" unsigned merged_unsigned(unsigned);
extern "C" unsigned merged_shift(unsigned);
extern "C" int sign_limit_control(int);
extern "C" unsigned width_limit_control(unsigned);
extern "C" int negative_divisor_control(int);
int main() {
    struct Signed {int x,quot,limit,neg;};
    const Signed s[]={{0,0,0,0},{1,0,0,0},{14,0,0,0},{15,1,0,-1},
        {16,1,0,-1},{-1,0,0,0},{-14,0,0,0},{-15,-1,0,1},{-16,-1,0,1},
        {-2147483647-1,-143165576,-1,143165576},{2147483647,143165576,0,-143165576}};
    for(auto c:s)
        if(merged_signed(c.x)!=c.quot || sign_limit_control(c.x)!=c.limit ||
            negative_divisor_control(c.x)!=c.neg)return 1;
    struct Unsigned {unsigned x,quot,shift;};
    const Unsigned u[]={{0u,0u,0u},{14u,0u,0u},{15u,1u,0u},{16u,1u,0u},
        {55u,3u,0u},{56u,3u,1u},{57u,3u,1u},
        {2147483648u,143165576u,38347922u},{4294967295u,286331153u,76695844u}};
    for(auto c:u)
        if(merged_unsigned(c.x)!=c.quot || merged_shift(c.x)!=c.shift ||
            width_limit_control(c.x)!=0u)return 2;
}
