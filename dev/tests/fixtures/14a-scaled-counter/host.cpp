// SPDX-License-Identifier: Apache-2.0
#include <cstdio>
extern "C" void literal_scale(volatile long long*,long long);
extern "C" void invariant_scale(volatile long long*,long long,long long);
extern "C" void varying_scale(volatile long long*,long long);
using Output = long long[8];
using Expected = const long long(&)[8];
static void init(Output& a) { for (auto& v:a) v=-999; }
static bool same(const Output& a,Expected b) {
    for (unsigned k=0;k<8;++k) if(a[k]!=b[k]) return false;
    return true;
}
int main()
{
    Output a;
    init(a); literal_scale(a+1,0);
    const long long none[8]={-999,-999,-999,-999,-999,-999,-999,-999};
    if(!same(a,none)) return 1;
    init(a); literal_scale(a+1,1);
    const long long single[8]={-999,0,-999,-999,-999,-999,-999,-999};
    if(!same(a,single)) return 2;
    init(a); literal_scale(a+1,6);
    const long long fixed[8]={-999,0,13,26,39,52,65,-999};
    if(!same(a,fixed)) return 3;
    init(a); invariant_scale(a+1,6,7);
    const long long plus[8]={-999,21,28,35,42,49,56,-999};
    if(!same(a,plus)) return 4;
    init(a); invariant_scale(a+1,6,-11);
    const long long minus[8]={-999,-33,-44,-55,-66,-77,-88,-999};
    if(!same(a,minus)) return 5;
    init(a); invariant_scale(a+1,6,0);
    const long long zero[8]={-999,0,0,0,0,0,0,-999};
    if(!same(a,zero)) return 6;
    init(a); varying_scale(a+1,6);
    const long long varying[8]={-999,0,4,10,18,28,40,-999};
    if(!same(a,varying)) return 7;
}
