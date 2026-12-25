// SPDX-License-Identifier: Apache-2.0
extern "C" int floor_remainder32(int);
extern "C" long long floor_remainder64(long long);
extern "C" int reconstructed_remainder(int);
extern "C" int nonpower_remainder(int);
extern "C" int ordinary_remainder(int);
int main()
{
    struct Case { int x,floor,other,ordinary; };
    const Case cases[]={
        {0,0,0,0},{1,1,1,1},{15,15,0,15},{16,0,1,0},{17,1,2,1},
        {-1,15,14,-1},{-15,1,0,-15},{-16,0,14,0},{-17,15,13,-1},
        {-2147483647-1,0,7,0},{2147483647,15,7,15}
    };
    for(auto c:cases)
        if(floor_remainder32(c.x)!=c.floor || reconstructed_remainder(c.x)!=c.floor ||
           nonpower_remainder(c.x)!=c.other || ordinary_remainder(c.x)!=c.ordinary)return 1;
    struct Wide { long long x,want; };
    const Wide wide[]={{0,0},{255,255},{256,0},{257,1},{-1,255},{-255,1},
        {-256,0},{-257,255},{-9223372036854775807ll-1,0},{9223372036854775807ll,255}};
    for(auto c:wide) if(floor_remainder64(c.x)!=c.want)return 2;
}
