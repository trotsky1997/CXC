// SPDX-License-Identifier: Apache-2.0
extern "C" int signed_table(int);
extern "C" unsigned high_table(unsigned);
extern "C" unsigned effect_switch(int);
static unsigned calls,last;
extern "C" unsigned marker(unsigned arg) { ++calls; last=arg; return arg+1u; }
int main() {
    struct SignedCase { int key,want; unsigned arg; };
    const SignedCase s[]={{-2147483647-1,-77,70u},{-5,-77,70u},{-4,10101,10u},
        {-3,-62007,20u},{-2,-77,70u},{-1,54321,30u},{0,-927,40u},{1,-77,70u},
        {2,314159,50u},{3,-70001,60u},{4,-77,70u},{2147483647,-77,70u}};
    unsigned count=0;
    for(auto c:s) {
        ++count;
        if(signed_table(c.key)!=c.want || effect_switch(c.key)!=c.arg+1u ||
           last!=c.arg || calls!=count) return 1;
    }
    struct UnsignedCase { unsigned key,want; };
    const UnsignedCase u[]={{0u,17u},{1u,17u},{2147483648u,17u},
        {4294967288u,17u},{4294967289u,99123u},{4294967290u,5u},{4294967291u,17u},
        {4294967292u,0xffffffffu},{4294967293u,17u},{4294967294u,1234567890u},
        {4294967295u,63u}};
    for(auto c:u) if(high_table(c.key)!=c.want)return 2;
}
