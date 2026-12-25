// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned safe_choice(int,unsigned,unsigned);
extern "C" unsigned conditional_div(unsigned,unsigned);
extern "C" unsigned conditional_read(int,const unsigned*);
extern "C" unsigned conditional_call(int,unsigned);
static unsigned calls,last;
extern "C" unsigned marker(unsigned x) { ++calls; last=x; return x+1u; }
int main()
{
    if(safe_choice(1,5u,3u)!=12u) return 1;
    if(safe_choice(0,5u,3u)!=6u) return 2;
    if(safe_choice(-1,0xffffffffu,0u)!=6u) return 3;
    if(safe_choice(0,0u,0xffffffffu)!=0xfffffffau) return 4;
    if(conditional_div(0u,55u)!=99u) return 5;
    if(conditional_div(0u,0u)!=99u) return 6;
    if(conditional_div(3u,55u)!=18u) return 7;
    if(conditional_div(1u,0xffffffffu)!=0xffffffffu) return 8;
    unsigned value=123u;
    if(conditional_read(0,nullptr)!=77u) return 9;
    if(conditional_read(0,&value)!=77u) return 10;
    if(conditional_read(1,&value)!=123u) return 11;
    if(conditional_call(0,12u)!=88u || calls!=0u) return 12;
    if(conditional_call(1,45u)!=46u || calls!=1u || last!=45u) return 13;
    if(conditional_call(0,99u)!=88u || calls!=1u || last!=45u) return 14;
}
