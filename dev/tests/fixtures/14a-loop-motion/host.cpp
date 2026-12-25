// SPDX-License-Identifier: Apache-2.0
extern "C" void invariant_product(volatile unsigned*,unsigned,unsigned,unsigned);
extern "C" void guarded_loop_div(volatile unsigned*,unsigned,unsigned,unsigned);
extern "C" void guarded_loop_signed(volatile int*,int,int);
template<class T> static void init(T(&a)[6]) { for(auto& v:a) v=99; }
template<class T> static bool same(const T(&a)[6], const T(&expected)[6]) {
    for(unsigned i=0;i<6;++i) if(a[i]!=expected[i])return false;
    return true;
}
int main()
{
    unsigned a[6]; int b[6];
    const unsigned none[6]={99u,99u,99u,99u,99u,99u};
    init(a); invariant_product(a+1,0u,7u,9u);
    if(!same(a,none))return 1;
    init(a); invariant_product(a+1,4u,7u,9u);
    const unsigned product[6]={99u,63u,64u,65u,66u,99u};
    if(!same(a,product))return 2;
    init(a); invariant_product(a+1,4u,0xffffffffu,2u);
    const unsigned wrap[6]={99u,0xfffffffeu,0xffffffffu,0u,1u,99u};
    if(!same(a,wrap))return 3;
    init(a); guarded_loop_div(a+1,0u,73u,0u);
    if(!same(a,none))return 4;
    init(a); guarded_loop_div(a+1,4u,73u,3u);
    const unsigned div[6]={99u,24u,25u,26u,27u,99u};
    if(!same(a,div))return 5;
    init(b); guarded_loop_signed(b+1,0,-2147483647-1);
    const int signed_none[6]={99,99,99,99,99,99};
    if(!same(b,signed_none))return 6;
    init(b); guarded_loop_signed(b+1,4,7);
    const int signed_div[6]={99,-7,-6,-5,-4,99};
    if(!same(b,signed_div))return 7;
}
