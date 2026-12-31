// SPDX-License-Identifier: Apache-2.0
using Bounded=int[64];using Excess=int[2];using Unknown=int[];
struct ExplicitOnly{explicit operator int() const;};
static_assert(__is_constructible(Bounded,int));
static_assert(__is_constructible(Bounded,double,int));
static_assert(__is_nothrow_constructible(Bounded,double,int));
static_assert(__is_trivially_constructible(Bounded,double,int));
static_assert(!__is_constructible(Excess,int,int,int));
static_assert(!__is_constructible(Excess,ExplicitOnly));
static_assert(!__is_constructible(Unknown));
int order=0;
double first(){order=1;return 19.75;}
int second(){order=order*10+2;return 23;}
int main(){
    Bounded a(first(),second());
    if(order!=12||a[0]!=19||a[1]!=23)return 1;
    for(unsigned i=2;i<64;++i)if(a[i]!=0)return 2;
    char text[3]("ok");if(text[0]!='o'||text[1]!='k'||text[2]!=0)return 3;
    return 42;
}
