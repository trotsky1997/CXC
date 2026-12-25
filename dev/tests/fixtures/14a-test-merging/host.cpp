// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned signed_range(int);
extern "C" unsigned wrap_range(unsigned);
extern "C" unsigned merged_mask(unsigned);
extern "C" unsigned contradictory_mask(unsigned);
extern "C" unsigned separate_ranges(int);
extern "C" unsigned overlapping_mask(unsigned);
extern "C" unsigned inequality_union(unsigned);
extern "C" unsigned conflicting_mask(unsigned);
extern "C" unsigned equality_union_control(unsigned);
int main() {
    struct Signed { int key; unsigned one,two; };
    const Signed s[]={{-2147483647-1,0,0},{-8,0,0},{-7,1,1},{-3,1,1},
        {-2,1,0},{0,1,0},{4,1,0},{5,1,1},{8,1,1},{9,1,0},
        {15,1,0},{16,0,0},{2147483647,0,0}};
    for(auto c:s) if(signed_range(c.key)!=c.one || separate_ranges(c.key)!=c.two)return 1;
    struct Unsigned { unsigned key,want; };
    const Unsigned u[]={{0u,1u},{1u,1u},{2u,1u},{3u,0u},{2147483648u,0u},
        {4294967292u,0u},{4294967293u,1u},{4294967294u,1u},{4294967295u,1u}};
    for(auto c:u) if(wrap_range(c.key)!=c.want)return 2;
    const Unsigned m[]={{0u,0u},{0xa0u,0u},{0xa4u,0u},{0xa5u,1u},{0xa6u,0u},
        {0xb5u,0u},{0x123456a5u,1u},{0xffffffa5u,1u},{0xffffffffu,0u}};
    for(auto c:m) if(merged_mask(c.key)!=c.want || contradictory_mask(c.key)!=0u ||
        inequality_union(c.key)!=1u-c.want || conflicting_mask(c.key)!=0u)return 3;
    const Unsigned overlap[]={{0u,0u},{0x24u,0u},{0x25u,1u},{0x65u,1u},
        {0x29u,0u},{0x2du,0u},{0xa5u,1u},{0xffffffffu,0u}};
    for(auto c:overlap)if(overlapping_mask(c.key)!=c.want)return 4;
    const Unsigned unions[]={{0xa0u,1u},{5u,1u},{0xa5u,1u},{0x15u,1u},
        {0x16u,0u},{0x90u,0u},{0xffffffa5u,1u}};
    for(auto c:unions)if(equality_union_control(c.key)!=c.want)return 5;
}
