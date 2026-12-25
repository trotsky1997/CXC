// SPDX-License-Identifier: Apache-2.0
extern "C" long long shifted_sign64(long long);
extern "C" int shifted_sign32(int);
extern "C" long long shifted_sign_deep(long long);
extern "C" long long short_shift_control(long long);
extern "C" long long logical_shift_control(unsigned long long);
int main() {
    struct Wide {long long x,out32,out40,shorter;};
    const Wide wide[]={{0,0,0,0},{1,0,0,0},{-1,-1,-1,-1},
        {4294967296ll,1,0,2},{-4294967296ll,-1,-1,-2},
        {9223372036854775807ll,2147483647ll,8388607ll,-1},
        {-9223372036854775807ll-1,-2147483647ll-1,-8388608ll,0}};
    for(auto c:wide) if(shifted_sign64(c.x)!=c.out32||shifted_sign_deep(c.x)!=c.out40||
        short_shift_control(c.x)!=c.shorter)return 1;
    struct Small {int x,want;};
    const Small small[]={{0,0},{1,0},{65536,1},{-1,-1},{-65536,-1},
        {2147483647,32767},{-2147483647-1,-32768}};
    for(auto c:small)if(shifted_sign32(c.x)!=c.want)return 2;
    if(logical_shift_control(0xffffffffffffffffull)!=-1ll||
       logical_shift_control(0x8000000000000000ull)!=-2147483647ll-1||
       logical_shift_control(0x7fffffff00000000ull)!=2147483647ll)return 3;
}
