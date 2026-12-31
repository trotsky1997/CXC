// SPDX-License-Identifier: Apache-2.0
struct Flat { int a; int b=5; };
struct Dependent { int a; int b=a+1; };
static int calls;
int compute(int i){++calls;if(i<0)throw i;return i+1;}
int safe(int i) noexcept {return i+1;}
struct Checked { int a; int b=compute(a); };
struct Safe { int a; int b=safe(a); };
enum class Kind { active, idle };
struct Cursor {Kind kind; int* address; int remaining=0;};
static_assert(__is_constructible(Flat,int));
static_assert(__is_nothrow_constructible(Flat,int));
static_assert(__is_trivially_constructible(Flat,int));
static_assert(__is_trivially_constructible(Dependent,int));
static_assert(__is_constructible(Checked,int));
static_assert(!__is_nothrow_constructible(Checked,int));
static_assert(!__is_trivially_constructible(Checked,int));
static_assert(__is_nothrow_constructible(Checked,int,int));
static_assert(__is_trivially_constructible(Checked,int,int));
static_assert(__is_nothrow_constructible(Safe,int));
static_assert(!__is_trivially_constructible(Safe,int));
static_assert(!__is_constructible(Cursor,int,int*));
static_assert(__is_constructible(Cursor,Kind,int*));
static_assert(!__is_constructible(Dependent,void*));
int main(){
    Flat a(9);
    Dependent b(41);
    Checked c(39);
    Checked d(-2,4);
    if(a.b!=5||b.b!=42||c.b!=40||d.b!=4||calls!=1)return 1;
    try{Checked bad(-1);return 2;}catch(int i){if(i!=-1||calls!=2)return 3;}
    Cursor pos(Kind::active,&b.b);
    if(pos.kind!=Kind::active||pos.remaining!=0)return 4;
    return *pos.address;
}
