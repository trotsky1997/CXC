// SPDX-License-Identifier: Apache-2.0
struct Flat { int a; double b; };
struct ExplicitSource { explicit operator int() const; };
static_assert(__is_constructible(Flat,int,double));
static_assert(__is_constructible(Flat,double,int));
static_assert(__is_constructible(Flat,int));
static_assert(!__is_constructible(Flat,int,int,int));
static_assert(!__is_constructible(Flat,ExplicitSource));
static_assert(__is_nothrow_constructible(Flat,int,double));
static_assert(__is_trivially_constructible(Flat,int,double));
static_assert(__is_constructible(Flat,const Flat&));
static_assert(__is_constructible(Flat,Flat&&));
struct SixtyFour { int f0,f1,f2,f3,f4,f5,f6,f7,f8,f9,f10,f11,f12,f13,f14,f15,f16,f17,f18,f19,f20,f21,f22,f23,f24,f25,f26,f27,f28,f29,f30,f31,f32,f33,f34,f35,f36,f37,f38,f39,f40,f41,f42,f43,f44,f45,f46,f47,f48,f49,f50,f51,f52,f53,f54,f55,f56,f57,f58,f59,f60,f61,f62,f63; };
static_assert(__is_constructible(SixtyFour,int));
int order;
double first(){order=order*10+1;return 19.75;}
int second(){order=order*10+2;return 23;}
int main(){
    Flat a(first(),second());
    if(order!=12||a.a!=19||a.b!=23.0)return 1;
    Flat b(42);
    if(b.a!=42||b.b!=0.0)return 2;
    Flat c(a); Flat e(static_cast<Flat&&>(c));
    if(e.a!=19||e.b!=23.0)return 3;
    SixtyFour bounded(42);
    if(bounded.f0!=42||bounded.f63!=0)return 4;
    return 42;
}
