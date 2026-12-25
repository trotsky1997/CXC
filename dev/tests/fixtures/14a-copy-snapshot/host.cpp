// SPDX-License-Identifier: Apache-2.0
struct Quad { unsigned long long a,b,c,d; };
extern "C" void copy_through_local(Quad*,const Quad*);
extern "C" void copy_after_store(Quad*,Quad*,unsigned long long);
extern "C" void copy_after_call(Quad*,Quad*);
static unsigned calls;
extern "C" void mutate_quad(Quad* p) {
    ++calls; p->a=101; p->b=102; p->c=103; p->d=104;
}
static bool eq(const Quad& q,unsigned long long a,unsigned long long b,
               unsigned long long c,unsigned long long d) {
    return q.a==a&&q.b==b&&q.c==c&&q.d==d;
}
int main() {
    Quad x{9,8,7,6},y{1,2,3,4};
    copy_through_local(&x,&y);
    if(!eq(x,1,2,3,4)||!eq(y,1,2,3,4))return 1;
    copy_through_local(&x,&x);
    if(!eq(x,1,2,3,4))return 2;
    copy_after_store(&x,&y,99);
    if(!eq(x,1,2,3,4)||!eq(y,99,2,3,4))return 3;
    copy_after_store(&y,&y,77);
    if(!eq(y,99,2,3,4))return 4;
    copy_after_call(&x,&y);
    if(!eq(x,99,2,3,4)||!eq(y,101,102,103,104)||calls!=1)return 5;
    Quad z{0,0xffffffffffffffffull,17,88};
    copy_after_call(&z,&z);
    if(!eq(z,0,0xffffffffffffffffull,17,88)||calls!=2)return 6;
}
