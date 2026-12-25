// SPDX-License-Identifier: Apache-2.0
extern "C" void invariant_product(volatile unsigned* out,unsigned n,unsigned a,unsigned b) {
    for(unsigned i=0;i<n;++i) out[i]=a*b+i;
}
extern "C" void guarded_loop_div(volatile unsigned* out,unsigned n,unsigned x,unsigned d) {
    for(unsigned i=0;i<n;++i) out[i]=x/d+i;
}
extern "C" void guarded_loop_signed(volatile int* out,int n,int x) {
    for(int i=0;i<n;++i) out[i]=x/-1+i;
}
