// SPDX-License-Identifier: Apache-2.0
struct Quad { unsigned long long a,b,c,d; };
extern "C" void mutate_quad(Quad*);
extern "C" void copy_through_local(Quad* dst,const Quad* src) {
    Quad snapshot=*src;
    *dst=snapshot;
}
extern "C" void copy_after_store(Quad* dst,Quad* src,unsigned long long value) {
    Quad snapshot=*src;
    src->a=value;
    *dst=snapshot;
}
extern "C" void copy_after_call(Quad* dst,Quad* src) {
    Quad snapshot=*src;
    mutate_quad(src);
    *dst=snapshot;
}
