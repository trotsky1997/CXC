// SPDX-License-Identifier: Apache-2.0
struct Packet { unsigned a,b,c,d; };
extern "C" unsigned zero_then_write(Packet*,unsigned);
extern "C" unsigned copy_then_change(Packet*,Packet*,unsigned);
extern "C" unsigned copy_then_field(Packet*,const Packet*,unsigned);
static bool eq(const Packet& p,unsigned a,unsigned b,unsigned c,unsigned d) {
    return p.a==a&&p.b==b&&p.c==c&&p.d==d;
}
int main() {
    Packet x{1u,2u,3u,4u},y{5u,6u,7u,8u};
    if(zero_then_write(&x,19u)!=0u || !eq(x,0u,19u,0u,0u)) return 1;
    if(copy_then_change(&x,&y,42u)!=5u || !eq(x,5u,6u,7u,8u) ||
       !eq(y,42u,6u,7u,8u)) return 2;
    if(copy_then_change(&y,&y,99u)!=99u || !eq(y,99u,6u,7u,8u)) return 3;
    if(copy_then_field(&x,&y,13u)!=99u || !eq(x,99u,13u,7u,8u) ||
       !eq(y,99u,6u,7u,8u)) return 4;
    if(copy_then_field(&y,&y,0xffffffffu)!=99u || !eq(y,99u,0xffffffffu,7u,8u)) return 5;
    if(zero_then_write(&x,0xffffffffu)!=0u || !eq(x,0u,0xffffffffu,0u,0u)) return 6;
}
