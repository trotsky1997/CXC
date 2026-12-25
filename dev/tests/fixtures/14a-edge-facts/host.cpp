// SPDX-License-Identifier: Apache-2.0
extern "C" unsigned edge_zero(unsigned);
extern "C" unsigned edge_range(int);
extern "C" unsigned merge_control(unsigned);
static unsigned calls,last,errors;
extern "C" unsigned marker(unsigned x) { ++calls; last=x; return x+100u; }
extern "C" unsigned impossible(unsigned) { ++errors; return 999u; }
int main()
{
    if(edge_zero(0u)!=107u || last!=0u || calls!=1u) return 1;
    if(edge_zero(1u)!=101u || last!=1u || calls!=2u) return 2;
    if(edge_zero(0xffffffffu)!=99u || last!=0xffffffffu || calls!=3u) return 3;
    if(edge_range(-2147483647-1)!=111u || last!=11u || calls!=4u) return 4;
    if(edge_range(-1)!=111u || last!=11u || calls!=5u) return 5;
    if(edge_range(0)!=133u || last!=33u || calls!=6u) return 6;
    if(edge_range(8)!=133u || last!=33u || calls!=7u) return 7;
    if(edge_range(9)!=122u || last!=22u || calls!=8u) return 8;
    if(edge_range(2147483647)!=122u || last!=22u || calls!=9u) return 9;
    if(merge_control(0u)!=111u || last!=10u || calls!=10u) return 10;
    if(merge_control(9u)!=122u || last!=20u || calls!=11u) return 11;
    if(errors!=0u) return 12;
}
