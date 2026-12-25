// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned recur4(unsigned);
extern "C" unsigned recur_inverted4(unsigned);
extern "C" unsigned recur_short(unsigned);
int main() {
    struct Case { unsigned x,normal,inverted,shorter; };
    // Literal independent finite recurrence outcomes.
    const Case cases[]={
        {0x00000000u,0x00000000u,0x98787878u,0x00000000u},
        {0x00000001u,0x6f0f0f0fu,0xf7777777u,0xde1e1e1eu},
        {0x00000002u,0xde1e1e1eu,0x46666666u,0xf7777777u},
        {0x00000003u,0xb1111111u,0x29696969u,0x29696969u},
        {0x00000004u,0xf7777777u,0x6f0f0f0fu,0xa5a5a5a5u},
        {0x00000005u,0x98787878u,0x00000000u,0x7bbbbbbbu},
        {0x00000007u,0x46666666u,0xde1e1e1eu,0x8cccccccu},
        {0x00000008u,0xa5a5a5a5u,0x3dddddddu,0x00000001u},
        {0x00000009u,0xcaaaaaaau,0x52d2d2d2u,0xde1e1e1fu},
        {0x0000000fu,0xe3c3c3c3u,0x7bbbbbbbu,0x8ccccccdu},
        {0x00000010u,0x00000001u,0x98787879u,0x00000002u},
        {0x00000011u,0x6f0f0f0eu,0xf7777776u,0xde1e1e1cu},
        {0x80000000u,0x08000000u,0x90787878u,0x10000000u},
        {0xffffffffu,0xec3c3c3cu,0x74444444u,0x93333333u},
        {0x12345678u,0xa486e0c2u,0x3cfe98bau,0x02468acfu},
        {0x87654321u,0x67795b3du,0xff012345u,0xcef2b67au},
    };
    for(auto c:cases)
        if(recur4(c.x)!=c.normal || recur_inverted4(c.x)!=c.inverted || recur_short(c.x)!=c.shorter)return 1;
}
