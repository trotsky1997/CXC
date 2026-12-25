// SPDX-License-Identifier: Apache-2.0
struct Pair { unsigned a,b; };
extern "C" unsigned direct_forward(unsigned*,unsigned);
extern "C" unsigned distinct_field_forward(Pair*,unsigned,unsigned);
extern "C" unsigned may_alias(unsigned*,unsigned*,unsigned,unsigned);
extern "C" unsigned call_changes(unsigned*,unsigned);
extern "C" unsigned volatile_control(volatile unsigned*,unsigned);
static unsigned calls;
extern "C" void mutate(unsigned* p) { *p=91u; ++calls; }
int main()
{
    unsigned x=0u,y=0u;
    Pair p{0u,0u};
    if(direct_forward(&x,12u)!=12u || x!=12u) return 1;
    if(distinct_field_forward(&p,7u,9u)!=7u || p.a!=7u || p.b!=9u) return 2;
    if(may_alias(&x,&y,20u,30u)!=20u || x!=20u || y!=30u) return 3;
    if(may_alias(&x,&x,40u,50u)!=50u || x!=50u) return 4;
    if(call_changes(&x,11u)!=91u || x!=91u || calls!=1u) return 5;
    if(volatile_control(&y,60u)!=60u || y!=60u) return 6;
    if(direct_forward(&x,0xffffffffu)!=0xffffffffu || x!=0xffffffffu) return 7;
}
