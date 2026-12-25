// SPDX-License-Identifier: Apache-2.0
struct Pair { unsigned a,b; };
extern "C" void mutate(unsigned*);
extern "C" unsigned direct_forward(unsigned* p,unsigned value) {
    *p=value;
    return *p;
}
extern "C" unsigned distinct_field_forward(Pair* p,unsigned value,unsigned other) {
    p->a=value;
    p->b=other;
    return p->a;
}
extern "C" unsigned may_alias(unsigned* p,unsigned* q,unsigned value,unsigned other) {
    *p=value;
    *q=other;
    return *p;
}
extern "C" unsigned call_changes(unsigned* p,unsigned value) {
    *p=value;
    mutate(p);
    return *p;
}
extern "C" unsigned volatile_control(volatile unsigned* p,unsigned value) {
    *p=value;
    return *p;
}
