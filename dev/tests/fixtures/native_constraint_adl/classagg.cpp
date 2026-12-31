// SPDX-License-Identifier: Apache-2.0
#include <string>
struct Point {int n;};
struct Value {Point point; int next=point.n+1;};
struct Wrong {};
struct Wrapped {std::string label; int size=5;};
struct NoDefault {NoDefault()=delete;};
struct Incomplete {int n; NoDefault rest;};
struct Throws { Throws(){throw 42;} };
struct Omitted {int n; Throws rest;};
static_assert(__is_constructible(Value,Point));
static_assert(!__is_constructible(Value,int));
static_assert(__is_trivially_constructible(Value,Point));
static_assert(__is_nothrow_constructible(Value,const Point&));
static_assert(!__is_constructible(Wrapped,Wrong));
static_assert(__is_constructible(Wrapped,std::string));
static_assert(__is_constructible(Wrapped,const char*));
static_assert(!__is_constructible(Incomplete,int));
static_assert(!__is_nothrow_constructible(Omitted,int));
int main(){
    Point point{4};
    Value v(point);
    if(v.next!=5)return 1;
    Wrapped w("abc");
    if(w.label!="abc"||w.size!=5)return 2;
    try {Omitted fail(0);return 3;} catch(int n){return n;}
}
