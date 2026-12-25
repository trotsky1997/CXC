// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned tail_sum(unsigned,unsigned);
extern "C" unsigned additive_sum(unsigned);
extern "C" unsigned frame_tail(unsigned,const unsigned*);
int main()
{
    if(tail_sum(0u,9u)!=9u) return 1;
    if(tail_sum(1u,9u)!=10u) return 2;
    if(tail_sum(6u,9u)!=30u) return 3;
    if(tail_sum(100u,0u)!=5050u) return 4;
    if(tail_sum(3u,0xffffffffu)!=5u) return 5;
    if(additive_sum(0u)!=5u) return 6;
    if(additive_sum(1u)!=6u) return 7;
    if(additive_sum(6u)!=26u) return 8;
    if(additive_sum(100u)!=5055u) return 9;
    unsigned prior=77u;
    if(frame_tail(0u,&prior)!=77u || prior!=77u) return 10;
    if(frame_tail(1u,&prior)!=11u || prior!=77u) return 11;
    if(frame_tail(2u,&prior)!=11u || prior!=77u) return 12;
    if(frame_tail(8u,&prior)!=11u || prior!=77u) return 13;
}
