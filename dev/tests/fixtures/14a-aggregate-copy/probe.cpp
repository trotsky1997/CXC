// SPDX-License-Identifier: Apache-2.0
struct Packet { unsigned a,b,c,d; };
extern "C" unsigned zero_then_write(Packet* p,unsigned value) {
    *p=Packet{};
    p->b=value;
    return p->c;
}
extern "C" unsigned copy_then_change(Packet* dst,Packet* src,unsigned value) {
    *dst=*src;
    src->a=value;
    return dst->a;
}
extern "C" unsigned copy_then_field(Packet* dst,const Packet* src,unsigned value) {
    *dst=*src;
    dst->b=value;
    return dst->a;
}
