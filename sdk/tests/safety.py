#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Verify CXC Strict at the frontend, then compile and run the dynamic checks."""
import argparse
import concurrent.futures as cf
import json
import os
from pathlib import Path
import subprocess
import tempfile
import sys

cases = []
def example(name, code, body, *flags, run=None):
    cases.append((name, code, body, flags, run))

example("user unreachable", "CX1013", "int f(){__builtin_unreachable();}")
example("generated unreachable", "", """
template<class T> int f(T t) { return match (t) { case 42 => 1; case _ => 0; }; }
int g() { return f(42); }
""", "--experimental=pattern-matching")
example("ordinary C++", "", "int twice(int a) { return a+a; }")

# Owning variant storage can change active alternatives and destroy old
# referents, including a failed emplacement followed by a caught exception.
variant_header = "#include <variant>\n"
example("variant borrow live", "", variant_header +
        "int f(){std::variant<int,long> v{3};const int& x=std::get<int>(v);return x;}")
example("variant borrow emplace", "CX2003", variant_header +
        "int f(){std::variant<int,long> v{3};const int& x=std::get<int>(v);v.emplace<long>(4);return x;}")
example("variant mutable parameter invalidates borrow", "CX2003", variant_header +
        "void update(std::variant<int,long>&);int f(){std::variant<int,long> v{3};const int& x=std::get<int>(v);update(v);return x;}")
example("variant borrow ends before emplace", "", variant_header +
        "long f(){std::variant<int,long> v{3};{const int& x=std::get<int>(v);(void)x;}v.emplace<long>(4);return std::get<long>(v);}")

example("unevaluated pointer", "", "int f(int *p){return sizeof(*p)==sizeof(int);}")
example("multiply", "", "int f(int a, int b){return a*b;}")
example("aliases", "CX1003", "using Ptr=int*; int f(Ptr p){return *p;}")
example("arrow", "CX1003", "struct S{int a;}; int f(S*p){return p->a;}")
example("macro", "CX1003", "#define DEREF(x) (*(x))\nint f(int*p){return DEREF(p);}")
example("template", "CX1003", "template<class P> int get(P p){return *p;} int f(int*x){return get(x);}")
example("overloaded star", "", "struct S{int operator*()const{return 3;}};int f(S s){return *s;}")
example("overloaded subscript", "", "struct S{int operator[](int)const{return 3;}};int f(S s){return s[0];}")
example("allocation", "CX1001", "int* f(){return new int{7};}")
example("placement", "CX1001", "#include <new>\nint* f(void*x){return new (x) int(1);}")
example("release", "CX1002", "void f(int*p){delete p;}")
example("pointer offset", "CX1004", "int* f(int*p){return p+1;}")
example("pointer increment", "CX1004", "void f(int*p){++p;}")

# The compiler owns the hidden cursor of a bounded language or SDK range.
# These checks also exercise explicit pointer operations at the very same
# macro expansion point and inside nested range scopes.
ilist = "#include <initializer_list>\n"
array_header = "#include <array>\n"
example("range cursor braced list", "", ilist +
        "int f(){int n=0; for(bool b:{false,true}){if(b) ++n;} return n;}")
example("range cursor portable list", "", ilist +
        "void f(){for(bool b:{false,true}){(void)b;}}", "--portable")
example("range cursor portable user arithmetic", "CX3008", ilist +
        "int f(){int n=0; for(bool b:{false,true}){if(b) ++n;} return n;}", "--portable")
example("range cursor fixed array", "", "void f(){int a[]={1,2};for(auto& v:a){v=7;}}")
example("range cursor literal", "", 'void f(){for(char c:"abc"){(void)c;}}')
example("range cursor const reference", "",
        "void f(const int (&a)[2]){for(const auto& v:a){(void)v;}}", "--portable")
example("range cursor multidimensional", "",
        "void f(){int a[2][2]={{1,2},{3,4}};for(auto& row:a)for(int x:row){(void)x;}}")
example("range cursor nested binding", "", ilist +
        "void f(){for(int v:{1,2}){int a[]={v};for(auto x:a){(void)x;}}}")
example("range cursor template", "",
        "template<class T>void f(T&& a){for(auto x:a){(void)x;}}void g(){int a[]={1};f(a);}")
example("range cursor named list", "", ilist +
        "void f(std::initializer_list<int> a){for(auto x:a){(void)x;}}", "--verified")
example("range cursor std array", "", array_header +
        "void f(){std::array<int,2> a{1,2};for(auto& v:a){v=8;}}")
example("range cursor const std array", "", array_header +
        "void f(const std::array<int,2>& a){for(auto v:a){(void)v;}}")
example("range cursor empty std array", "", array_header +
        "void f(){std::array<int,0> a{};for(int n:a){(void)n;}}")
example("range cursor explicit pointer", "CX1004",
        "void f(int* for_begin){int a[]={1};for(int x:a){(void)x;++for_begin;}}")
example("range cursor pointer elements", "CX1003", ilist +
        "void f(){int i=3;for(auto p:{&i}){(void)*p;}}")
example("range cursor explicit expression", "CX1003",
        "void f(int (*p)[2]){for(int n:*p){(void)n;}}")
example("range cursor macro dereference", "CX1003", ilist +
        "#define EACH(p) for(int n:{1}){(void)n;(void)*(p);}\nvoid f(int* p){EACH(p)}")
example("range cursor macro increment", "CX1004", ilist +
        "#define EACH(p) for(int n:{1}){(void)n;++(p);}\nvoid f(int* p){EACH(p)}")
example("range cursor manual library dereference", "CX1003", array_header +
        "int f(std::array<int,2>& a){return *a.begin();}")
example("range cursor raw member iterator", "CX1004",
        "struct R{int* begin();int* end();}; void f(R& a){for(int n:a){(void)n;}}")
example("range cursor raw ADL iterator", "CX1003",
        "struct R{};int* begin(R&);int* end(R&);void f(R& a){for(int n:a){(void)n;}}")
example("range cursor unrelated template", "CX1004",
        "namespace local{template<class T>struct array{T* begin();T* end();};}"
        "void f(local::array<int>& a){for(auto x:a){(void)x;}}")
example("range cursor custom iterator body", "CX1003",
        "struct Iter{int* p;int operator*(){return *p;}Iter& operator++();bool operator!=(Iter);};"
        "struct R{Iter begin(); Iter end();};void f(R& a){for(auto x:a){(void)x;}}")
example("range cursor visible iterator step", "CX1004",
        "struct Iter{int* p;int operator*();Iter& operator++(){++p;return *this;}bool operator!=(Iter);};"
        "struct R{Iter begin(); Iter end();};void f(R& a){for(auto x:a){(void)x;}}")
example("range cursor separate grant", "CX1004",
        "void f(int* p){int a[]={1};for(int n:a){(void)n;[[cx::unsafe(\"pointer_deref\")]]"
        "{(void)*p;}++p;}}", "-fcx-unsafe-categories")

example("pointer subscript", "CX1004", "int f(int*p){return p[0];}")
example("cast", "CX1005", "int *f(char*p){return reinterpret_cast<int*>(p);}")
example("qualifier", "CX1005", "int *f(const int*p){return const_cast<int*>(p);}")
example("C cast", "CX1012", "int f(double d){return (int)d;}")
example("memcpy", "CX1006", "#include <cstring>\nvoid f(void*a,void*b){std::memcpy(a,b,4);}")
example("malloc", "CX1001", "#include <cstdlib>\nvoid*f(){return std::malloc(8);}")
example("union", "CX1007", "union U{int i;float f;};int g(U u){return u.i;}")
example("inline asm", "CX1008", 'void f(){asm volatile("nop");}')
example("varargs", "CX1009", "void logn(int,...); void f(){logn(3,1,2,3);}")
example("foreign call", "CX1011", 'extern "C" void send_frame(int); void f(){send_frame(3);}')
example("foreign boundary", "", 'extern "C" void send_frame(int); void f(){[[cx::unsafe("ffi")]]{send_frame(3);}}')
example("indirect", "CX1014", 'int f(int(*p)()){return p();}')
example("mutable global", "CX1016", "int v; void f(){++v;}")
example("narrow", "-W", "int f(long long x){return x;}")
example("narrow float", "-W", "int f(double x){return x;}")
example("signedness", "-W", "unsigned f(int x){return x;}")
example("no return", "CX3010", "int f(bool b){if(b)return 1;}")
example("uninitialized", "CX2007", "int f(bool b){int x;if(b)x=1;return x;}")
example("both branches", "", "int f(bool b){int x;if(b)x=1;else x=0;return x;}")
example("branch returns", "", "int f(bool b){int x;if(b)return 1;else x=0;return x;}")
example("loop maybe skipped", "CX2007", "int f(bool b){int x;while(b){x=1;break;}return x;}")
example("unsafe retains initialization", "CX2007","int f(){[[cx::unsafe]]{int x;return x;}}")
example("unsafe retains constant bounds","CX3001","int f(){int a[2]={}; [[cx::unsafe]] {return a[2];}}")
example("array constant", "", "int f(){int a[2]={1,3};return a[1];}")
example("array negative", "CX3001", "int f(){int a[2]={1,3};return a[-1];}")
example("reversed pointer", "CX1004", "int f(int*p){return 0[p];}")
example("reversed extent", "CX3001", "int f(){int a[2]={};return 2[a];}")
example("template bounds", "CX3001", "template<unsigned I> int f(){int a[2]={};return a[I];} int g(){return f<2>();}")
example("template pointer", "CX1004", "template<class X> int f(X a){return a[0];} int g(int*p){return f(p);}")
example("nested extent", "CX3001", "int f(){int a[1][2]={};return a[0][2];}")
example("constexpr safe index","", "constexpr int k = 2; int f(){int a[3]={}; return a[k];}", "--portable")
example("constant division", "CX3004", "int f(int a){return a/0;}")
example("constant shift", "CX3006", "int f(int a){return a<<32;}")
example("portable add", "CX3008", "int f(int a,int b){return a+b;}", "--portable")
example("portable bounds", "CX3003", "int f(int i){int a[2]={};return a[i];}", "--portable")
example("portable constant", "", "int f(){return 12*8+1;}", "--portable")
example("unsafe boundary", "", "int read(int*p){[[cx::unsafe]]{return *p;}}")
example("capability", "", 'int read(int*p){[[cx::unsafe("pointer_deref")]]{return *p;}}',"-fcx-unsafe-categories")
example("capability required", "CX1102", 'int read(int*p){[[cx::unsafe]]{return *p;}}',"-fcx-unsafe-categories")
example("wrong capability", "CX1003", 'int read(int*p){[[cx::unsafe("allocation")]]{return *p;}}')
example("invalid capability", "CX1101", 'int read(int*p){[[cx::unsafe("typo")]]{return *p;}}')
example("block scope", "CX1003","int f(int*p){[[cx::unsafe]]{*p=7;}return *p;}")
example("nested lambda", "CX1003","int f(int*p){[[cx::unsafe]]{return [p]{return *p;}();}}")
example("unsafe body", "CX1003","[[cx::unsafe]] int f(int*p){return *p;}")
example("unsafe caller", "CX1010","[[cx::unsafe]] int f(int*p){[[cx::unsafe]]{return *p;}}int g(int*p){return f(p);}")
example("unsafe both", "","[[cx::unsafe]] int f(int*p){[[cx::unsafe]]{return *p;}}int g(int*p){[[cx::unsafe]]{return f(p);}}")
example("verified boundary", "CX1100","int f(){[[cx::unsafe]]{return 1;}}","--verified")
example("verified declaration", "CX1100","[[cx::unsafe]] int f();","--verified")
example("verified simple", "","int f(){return 5;}","--verified")
example("two writers in one call", "CX2001", "void set(int&,int&);void f(){int x=1;set(x,x);}")
example("const then mutable in one call", "CX2001", "void set(const int&,int&);void f(int& x){set(x,x);}")
example("mutable then const in one call", "CX2001", "void set(int&,const int&);void f(int x){set(x,x);}")
example("two readers in one call", "", "void read(const int&,const int&);void f(int x){read(x,x);}")
example("reference and value in one call", "", "void read(int&,int);void f(int x){read(x,x);}")
example("same named member", "CX2001", "struct S{int a,b;};void g(int&,int&);void f(S &s){g(s.a,s.a);}")
example("different named members", "", "struct S{int a,b;};void g(int&,int&);void f(S &s){g(s.a,s.b);}")
example("same inherited member function args", "CX2001", "struct S{void g(int&,int&);};void f(S s,int x){s.g(x,x);}")
example("two member bodies", "", "struct S{void g(int&,int&);};void f(S s,int x,int y){s.g(x,y);}")
example("distinct arguments", "", "void write(int&,int&);void f(){int x=1,y=2;write(x,y);write(y,x);}")
example("overlapping arguments via macro", "CX2001", "#define BOTH(a) g((a),(a))\nvoid g(int&,int&);void f(int x){BOTH(x);}")
example("overlapping arguments via template", "CX2001", "template<class T>void g(T&,T&);void f(int x){g(x,x);}")
example("borrow overlap", "CX2001", "int f(){int x=0; int&a=x; int&b=x;a++;b++;return x;}")
example("borrow ends", "", "int f(){int x=0;int&a=x;a++;int&b=x;b++;return x;}")
example("shared read", "", "int f(){int x=0;const int&a=x;const int&b=x;return a+b;}")
example("shared write", "CX2008", "int f(){int x=0;const int&a=x;x++;return a;}")
example("local return", "CX2004", "int& f(){int x=1;return x;}")
example("const ref local", "CX2004", "const int& f(){int x=1;return (x);}")
example("alias view", "CX2004", "#include <string>\n#include <string_view>\nusing sv=std::string_view;sv f(){std::string a=\"x\";return a;}")
example("no result main", "", "int main(){}")
example("both return", "", "int f(bool c){if(c)return 0;else return 1;}")
example("return or throw", "", "int f(bool c){if(c)throw 1;return 2;}")
example("valid contract", "", "[[cx::returns_borrowed_from(1,2)]] const int& f(const int&a,const int&b,bool c){return c?a:b;}")
example("invalid contract", "CX2011", "[[cx::returns_borrowed_from(1)]] const int& f(const int&,const int&b){return b;}")
example("temporary escape", "CX2006", "auto f(){int x=1;return [&]{return x;};}")
example("free twice", "CX2009", "#include <cstdlib>\nvoid f(void*p){[[cx::unsafe]]{std::free(p);std::free(p);}}")
example("null inside unsafe", "CX2010", "int f(){int*p=nullptr;[[cx::unsafe]]{return *p;}}")
example("vector invalidated","CX2003","#include <vector>\nint f(){std::vector<int> v{1};auto& x=v[0];v.push_back(2);return x;}")
example("vector copy","","#include <vector>\nint f(){std::vector<int> v{1};auto x=v[0];v.push_back(2);return x;}")
example("moved string","CX2002","#include <string>\nint f(){std::string a=\"a\";auto b=std::move(a);return a.empty();}")
example("moved branch","CX2002","#include <string>\nint f(bool flag){std::string a=\"a\";if(flag){auto b=std::move(a);}return a.empty();}")
example("move cast","","#include <string>\nint f(){std::string a=\"a\";static_cast<void>(std::move(a));return a.empty();}")
example("reinitialize","","#include <string>\nint f(){std::string a=\"a\";auto b=std::move(a);a=\"b\";return a.empty();}")
# The selected call consumes storage, not the spelling of a reference.
# All observations of moved-from strings here are defined ISO C++.
move_types = "#include <string>\n#include <utility>\nusing S=std::string;\n"
move_vector = move_types + "#include <vector>\nusing V=std::vector<S>;\n"
example("transfer reference source", "CX2002", move_types +
        "int f(){S x; S& r=x; S out=std::move(r); return x.empty();}")
example("transfer chained source", "CX2002", move_types +
        "int f(){S x; S& a=x; S& b=a; S out; out=std::move(b); return x.empty();}")
example("transfer guarded alias", "CX2002", move_types +
        "int f(bool b){S x; S& a=x; if(b){S out=std::move(a);} return x.empty();}")
example("transfer alias restores", "", move_types +
        'int f(){S x; S& a=x; S out=std::move(a); a="restored"; return x.empty();}')
example("transfer parameter restores", "", move_types +
        'int f(S& x){S out=std::move(x); x="restored"; return x.empty();}')
example("transfer rvalue parameter restores", "", move_types +
        'int f(S&& x){S out=std::move(x); x="restored"; return x.empty();}')
example("transfer alternative", "CX2002", move_types +
        "int f(bool b){S x,y; S out=std::move(b?x:y); return y.empty();}")
example("transfer alternative restores", "", move_types +
        'int f(bool b){S x,y; S out=b?std::move(x):std::move(y); x="x"; y="y"; return x.empty();}')
move_contract = move_types + "[[cx::returns_borrowed_from(2)]] S& pick(S&,S& y){return y;}"
example("transfer contract source", "CX2002", move_contract +
        "int f(){S x,y; S out=std::move(pick(x,y)); return y.empty();}")
example("transfer contract unaffected", "", move_contract +
        "int f(){S x,y; S out=std::move(pick(x,y)); return x.empty();}")
example("transfer copy overload", "", move_vector +
        "int f(){V v; const S x; v.push_back(std::move(x)); return x.empty();}")
example("transfer scalar unchanged", "", move_vector +
        "int f(){std::vector<int> v; int n=4; v.push_back(std::move(n)); return n;}")
example("transfer insert payload", "CX2002", move_vector +
        "int f(){S x; V v; v.insert(v.end(),std::move(x)); return x.empty();}")
example("transfer emplace payload", "CX2002", move_vector +
        "int f(){S x; V v; v.emplace(v.end(),std::move(x)); return x.empty();}")
example("transfer constructed temporary", "", move_vector +
        "int f(){S x; V v; v.push_back(S(x)); return x.empty();}")
example("transfer lvalue forward", "", move_vector +
        "int f(){S x; V v; v.push_back(std::forward<S&>(x)); return x.empty();}")
example("transfer forward list payload", "CX2002", move_types + "#include <forward_list>\n" +
        "int f(){S x; std::forward_list<S> v; v.insert_after(v.before_begin(),std::move(x)); return x.empty();}")
example("transfer deque front", "CX2002", move_types + "#include <deque>\n" +
        "int f(){S x; std::deque<S> v; v.push_front(std::move(x)); return x.empty();}")

# cx::json::value takes its object payload by value. Constructing the
# argument consumes the map once. Reading the map again is a separate use.
json_object = "#include <cx/json.hpp>\n#include <utility>\nusing namespace cx::json; object make();"
example("json object return","",json_object+
        'value schema(){auto doc=make();doc["$schema"]="doc";return doc;}')
example("json object explicit","",json_object+
        'value schema(){auto doc=make();doc["$schema"]="doc";return value(std::move(doc));}')
example("json object assign","",json_object+
        'void fill(object& obj){object properties;obj["properties"]=std::move(properties);}')
example("json object read after construction","CX2002",json_object+
        'bool schema(){auto doc=make();value out(std::move(doc));return doc.empty();}')
example("json object read after assignment","CX2002",json_object+
        'bool fill(object& obj){object properties;obj["properties"]=std::move(properties);'
        'return properties.empty();}')

example("dangling view","CX2004","#include <string>\n#include <string_view>\nstd::string_view f(){std::string x=\"hi\";return x;}")
example("optional","CX2005","#include <optional>\nint f(std::optional<int> a){return *a;}")
example("guarded optional","","#include <optional>\nint f(std::optional<int> a){if(!a)return 0;return *a;}")
example("reference thread","CX1015","#include <thread>\nvoid f(){int x=0;std::thread t([&]{++x;});t.join();}")
example("foreign source map","CX1110","#line 40 \"elsewhere.cpp\"\nint f(){return 0;}")
example("no sanitizer","CX1110",'__attribute__((no_sanitize("undefined"))) int f(int x){return x+1;}')
example("disabled warning","-", '#pragma GCC diagnostic ignored "-Wconversion"\nint f(long long x){return x;}')
example("disabled optimizer check","-", '#pragma GCC optimize ("wrapv")\nint f(int a){return a+1;}')
example("guarded move owner", "", "#include <memory>\nint f(std::unique_ptr<int> p){return p ? *p : 0;}")
example("portable vector","CX3003","#include <vector>\nint f(std::vector<int>&x){return x[0];}", "--portable")
example("release via alias", "CX2009", "#include <cstdlib>\nvoid f(void* p){[[cx::unsafe]]{auto q=p;std::free(q);std::free(p);}}")
example("released optional","CX2005","#include <optional>\nint f(std::optional<int> p){if(!p)return 0;p.reset();return *p;}")
example("optional has value","","#include <optional>\nint f(std::optional<int> p){return p.has_value()?*p:0;}")
example("prvalue optional can be empty","CX2005","#include <optional>\nstd::optional<int> g();int f(){auto v=g();return *v;}")
example("multiple UB diagnostics","CX3001","int f(int x){int a[2]={};return a[3] + x/0;}")
example("bare override","--flag","int main(){return 0;}","-fno-strict-overflow")
example("no sanitizer flag","--flag","int main(){return 0;}","-fno-sanitize=all")
example("std library","","#include <print>\n#include <vector>\nint main(){std::vector<int> v={1,2,3}; for(int x:v)std::println(\"{}\",x);}",run=0)
for op,source in {
        "signed overflow":"int main(){volatile int x=2147483647;return x+1;}",
        "division":"int main(){volatile int x=0;return 1/x;}",
        "negative shift":"int main(){volatile int x=-1;return 1<<x;}",
        "array":"int main(){volatile int x=3;int a[2]={};return a[x];}",
        "float cast":"int main(){volatile double x=1.e100;return static_cast<int>(x);}",
        "container":"#include <vector>\nint main(){volatile unsigned n=3; std::vector<int> v{1};return v[n];}",
        "signed quotient":"int main(){volatile int x=-1,y=-2147483647-1;return y/x;}"}.items():
    for opt in ("-O0","-O3"):
        example("trap "+op+" "+opt,"",source,opt,"-DNDEBUG",run="trap")


# Regression cases at the boundaries between typed operations, CFG and SDK contracts.
example("null literal outside", "CX1003", "int f(){return *static_cast<int*>(nullptr);}")
example("null literal inside", "CX2010", "int f(){[[cx::unsafe]]{return *static_cast<int*>(nullptr);}}")
example("divide minimum", "CX3004", "int f(){return (-2147483647 - 1)/-1;}")
example("remainder minimum", "CX3004", "int f(){return (-2147483647 - 1)%-1;}")
example("unsigned division", "", "unsigned f(unsigned x){return x/3u;}", "--portable")
example("constant sum overflow", "CX3009", "int f(){return 2147483647+1;}")
example("constant product overflow", "CX3009", "int f(){return 2000000000*2;}")
example("multiple declarations", "CX2007", "int f(){int x,y=5;return x+y;}")
example("never assigned member", "CX2007", "struct S{int x;}; int f(){S s; return s.x;}")
example("assigned member", "", "struct S{int x;}; int f(){S s; s.x=1; return s.x;}")
example("unassigned array", "CX2007", "int f(){int a[2];a[0]=3;return a[1];}")
example("assigned array", "", "int f(){int a[2];a[0]=3;return a[0];}")
example("independent branch initialization","CX2007","int f(bool b){int x;int y;if(b)x=1;else y=1;return x+y;}")
example("for break initialization", "CX2007", "int f(int n){int x;for(int i=0;i<n;++i){x=i;break;}return x;}")
example("do while initializes", "", "int f(){int x;do{x=1;}while(false);return x;}")
example("loop init explicit break", "", "int f(){int x;while(true){x=1;break;}return x;}")
example("switch default all init", "", "int f(int i){int x;switch(i){case 0:x=1;break;default:x=2;}return x;}")
example("switch without default", "CX2007", "int f(int i){int x;switch(i){case 0:x=1;break;}return x;}")
example("exceptional exit", "CX2007", "void g(); int f(){int x;try{g();x=2;}catch(...){}return x;}")
example("all caught paths initialize", "", "void g(); int f(){int x;try{g();x=2;}catch(...){x=3;}return x;}")
example("internal operator overload", "", "struct I{int x;int operator+(int z)const{return x+z;}}; int f(I a){return a+1;}")
example("category outside block","CX1003",'int f(int*p){[[cx::unsafe("pointer_deref")]]{*p=3;}return *p;}')
example("template grant", "", "template<class P> int get(P p){[[cx::unsafe]]{return *p;}} int f(int*x){return get(x);}")
example("unsafe annotation on variable","CX1103","[[cx::unsafe]] int x=1;")
example("confirmed global mutability", "", 'int x; void f(){[[cx::unsafe("global")]]{x=3;}}')
example("C function release","CX2009", "#include <cstdlib>\nint f(int*p){[[cx::unsafe]]{std::free(p);return *p;}}")
example("delete twice","CX2009","void f(int*p){[[cx::unsafe]]{delete p;delete p;}}")
example("after delete","CX2009","int f(int*p){[[cx::unsafe]]{delete p;return *p;}}")
example("operator new direct","CX1001","void* f(){return ::operator new(3);}")
example("operator delete direct","CX1002","void f(void*p){::operator delete(p);}")
example("raw cast through void", "CX1005", "int* f(void*p){return static_cast<int*>(p);}")
example("const reference branch","CX2001","int f(bool b){int x=1;int&a=x;if(b){int&c=x;c++;}return a;}")
example("conflicting mutation through function","CX2008","void inc(int&a){++a;} int f(){int x=1;const int&c=x;inc(x);return c;}")
example("passed const reference", "", "int read(const int&a){return a;} int f(){int x=1;const int&c=x;return read(x)+c;}")
example("rebind to outer","CX2004","#include <string>\n#include <string_view>\nint f(){std::string_view sv;{std::string x=\"a\";sv=x;}return sv.empty();}")
example("temporary local view","CX2004","#include <string>\n#include <string_view>\nint f(){std::string_view v=std::string(\"hello\");return v.empty();}")
example("literal view","","#include <string_view>\nstd::string_view f(){return \"hello\";}")
example("temporary returned view","CX2004","#include <string>\n#include <string_view>\nstd::string_view f(){return std::string(\"abc\");}")
example("owner span return","CX2004","#include <span>\nstd::span<int> f(){int a[2]={};return std::span<int>{a};}")
example("user contract outside storage","CX2004","[[cx::returns_borrowed_from(1)]]const int& id(const int& v){return v;}const int& f(){int a=3;return id(a);}")
example("reference through conditional","CX2004","const int& f(bool c,const int& v){int a=1;return c?v:a;}")
example("untrusted reference declaration","CX2011","[[cx::returns_borrowed_from(3)]] const int &f(const int& x){return x;}")
example("pointer to local","CX2004","int* f(){int x=1;return &x;}")
example("std pointer owner","","#include <memory>\nint f(){auto x=std::make_unique<int>(4);return *x;}")
example("use moved owner","CX2002","#include <memory>\nint f(){auto a=std::make_unique<int>(1);auto b=std::move(a);return *a;}")
example("moved by value","CX2002","#include <string>\nvoid send(std::string);int f(){std::string a;send(std::move(a));return a.empty();}")
example("move rvalue cast","","#include <string>\nvoid observe(std::string&&);int f(){std::string a;observe(std::move(a));return a.empty();}")
example("vector iterator invalidated","CX2003","#include <vector>\nint f(){std::vector<int> v{1};auto it=v.begin();v.clear();return *it;}")
example("vector view invalidated","CX2003","#include <span>\n#include <vector>\nint f(){std::vector<int> v{1};std::span<int> a(v);v.push_back(2);return a[0];}")
example("vector reference after write","CX2008","#include <vector>\nint f(){std::vector<int> v{1};const int& r=v[0];v[0]=2;return r;}")
example("vector conditional reference","CX2003","#include <vector>\nint f(bool b){std::vector<int> v{1};auto& a=v[0];if(b)v.reserve(20);return a;}")
example("optional mutation via call","CX2005","#include <optional>\nvoid change(std::optional<int>&); int f(std::optional<int>p){if(!p)return 0;change(p);return *p;}")
example("optional positive loop","","#include <optional>\nint f(std::optional<int>p){while(p){return *p;}return 0;}")
example("optional conditional both","","#include <optional>\nint f(std::optional<int>p){return p && *p==1;}")
example("optional negative condition","","#include <optional>\nint f(std::optional<int>p){return !p || *p==1;}")
example("optional via has_value","","#include <optional>\nint f(std::optional<int>a){if(a.has_value())return *a;return 0;}")
example("optional via emplace","","#include <optional>\nint f(){std::optional<int>a;a.emplace(1);return *a;}")
example("optional unchecked after swap","CX2005","#include <optional>\nint f(std::optional<int>a){if(!a)return 0;std::optional<int>b;a.swap(b);return *a;}")
# The value and error alternatives retain different sources. An owning
# alternative does not borrow a temporary wrapper; actual loans still escape.
expected_alternatives = """#include <expected>
#include <span>
#include <functional>
struct OwningError { enum Kind { invalid }; Kind kind; };
using Slice = std::span<int>;
using Result = std::expected<Slice, OwningError>;
"""
def alternative(name, expected, body):
    example("expected alternatives " + name, expected, expected_alternatives + body)

alternative("unexpected owning", "", "Result f(){return std::unexpected(OwningError{OwningError::invalid});}")
alternative("unexpected reference value", "", "std::expected<std::reference_wrapper<int>,OwningError> f(){return std::unexpected(OwningError{OwningError::invalid});}")
alternative("unexpect owning", "", "Result f(){return Result(std::unexpect,OwningError{OwningError::invalid});}")
alternative("unexpect temporary tag", "", "Result f(){return Result(std::unexpect_t{},OwningError{OwningError::invalid});}")
alternative("unexpected local owning", "", "Result f(){std::unexpected e(OwningError{OwningError::invalid});return e;}")
alternative("owning scalar value", "", "std::expected<int,Slice> f(){return 7;}")
alternative("owning record value", "", "std::expected<OwningError,Slice> f(){return OwningError{OwningError::invalid};}")
alternative("in-place owning", "", "std::expected<int,Slice> f(){return std::expected<int,Slice>(std::in_place,7);}")
alternative("borrowed value parameter", "", "Result f(Slice s){return s;}")
alternative("borrowed error parameter", "", "std::expected<int,Slice> f(Slice s){return std::unexpected(s);}")
alternative("unexpect borrowed parameter", "", "std::expected<int,Slice> f(Slice s){return std::expected<int,Slice>(std::unexpect_t{},s);}")
alternative("mixed valid branches", "", "Result f(bool b,Slice s){if(b)return std::unexpected(OwningError{OwningError::invalid});return s;}")
alternative("local value", "CX2004", "Result f(){int a[1]={};return Slice(a);}")
alternative("local error", "CX2004", "std::expected<int,Slice> f(){int a[1]={};return std::unexpected(Slice(a));}")
alternative("mixed local branch", "CX2004", "Result f(bool b){if(b)return std::unexpected(OwningError{OwningError::invalid});int a[1]={};return Slice(a);}")
alternative("copied local value", "CX2004", "Result f(){int a[1]={};Result r{Slice(a)};return r;}")
alternative("converting local value", "CX2004", "std::expected<std::span<const int>,OwningError> f(){int a[1]={};Result r{Slice(a)};return r;}")
alternative("unknown call local", "CX2004", "Result opaque(Slice);Result f(){int a[1]={};return opaque(Slice(a));}")
alternative("wrapper reference", "-W", "const Result& f(){return Result(std::unexpected(OwningError{OwningError::invalid}));}")
alternative("project unexpected name", "CX2004", "namespace project{struct unexpected{Slice value;operator Slice()const{return value;}};}Result f(){int a[1]={};return project::unexpected{Slice(a)};}")

example("expected unchecked","CX2005","#include <expected>\nint f(std::expected<int,int>a){return *a;}")
example("expected error before check","CX2005","#include <expected>\nint f(std::expected<int,int>a){return a.error();}")
example("expected checked error","","#include <expected>\nint f(std::expected<int,int>a){if(!a)return a.error();return *a;}")
example("std::ref to worker","CX1015","#include <thread>\n#include <functional>\nvoid add(int&x){x++;} void f(){int n=0;std::thread t(add,std::ref(n));t.join();}")
example("value capture thread","","#include <thread>\nvoid f(){int n=1;std::thread t([n]{(void)n;});t.join();}")
example("invalidation through reference","CX2003","#include <vector>\nvoid grow(std::vector<int>&v){v.push_back(2);}int f(){std::vector<int> v{1};int& x=v[0];grow(v);return x;}")
example("aggregate both branches", "", "struct S{int a,b;}; int f(bool c){S s;if(c)s.b=1;else s.b=2;return s.b;}")
example("aggregate missing branch", "CX2007", "struct S{int a,b;}; int f(bool c){S s;if(c)s.a=1;else s.b=2;return s.b;}")
example("array initialized by writes", "", "int f(int i){int a[2];a[0]=1;a[1]=2;return a[i];}")
example("array dynamic may be uninitialized","CX2007", "int f(int i){int a[2];a[0]=1;return a[i];}")
example("tuple value init", "", "struct S{int a,b;};int f(){S s{};return s.a+s.b;}")
example("array in template","CX2007","template<int N> int f(){int a[N];a[1]=4;return a[0];} int g(){return f<2>();}")
example("span from parameter", "", "#include <span>\nstd::span<int> f(int(&a)[2]){return std::span<int>{a};}")
example("temporary span alias", "CX2004", "#include <span>\nstd::span<int> f(){int a[2]={};auto v=std::span<int>{a};return v;}")
example("functional cast", "", "int f(int x){return int(x);}")
example("pointer upcast", "", "struct A{};struct B:A{}; A* f(B*x){return static_cast<A*>(x);}")
example("pointer downcast", "CX1005", "struct A{};struct B:A{}; B* f(A*x){return static_cast<B*>(x);}")
example("safe pointer cast", "", "int* f(void*v){[[cx::unsafe(\"cast\")]] {return static_cast<int*>(v);}}")
example("struct assigned through reference", "CX2007", "struct S {int a,b;}; int f(bool b){S s;if(b)s.a=4;return s.a;}")
example("static storage","CX1016","void f(){static int x=0;++x;}")


# Lifetime evidence follows every possible origin of a returned borrow,
# including calls through local aliases and joins after a reassignment.
second = 'const int& pick(const int& a,const int& b){return b;}'
explicit_second = '[[cx::returns_borrowed_from(2)]] ' + second
choose = '[[cx::returns_borrowed_from(1,2)]] const int& pick(const int&a,const int&b,bool c){return c?a:b;}'
vector2 = '#include <vector>\nint run(bool flag){std::vector<int>a{1},b{2};'
views = '#include <string>\n#include <string_view>\nusing sv=std::string_view;'
for tag, declaration in (("explicit", explicit_second), ("inferred", second)):
    example("origin local " + tag, "CX2004", declaration +
            "const int& run(const int& outer){int n=0;auto& x=pick(outer,n);return x;}")
    example("origin outer " + tag, "", declaration +
            "const int& run(const int& outer){int n=0;auto& x=pick(n,outer);return x;}")
    example("origin mutation " + tag, "CX2003", "#include <vector>\n" + declaration +
            "int run(){std::vector<int>a{1},b{2};auto& x=pick(a[0],b[0]);b.clear();return x;}")
    example("origin independent " + tag, "", "#include <vector>\n" + declaration +
            "int run(){std::vector<int>a{1},b{2};auto& x=pick(a[0],b[0]);a.clear();return x;}")
example("origin conditional local","CX2004",
        "const int& f(bool c,const int& x){int y=1;const int& a=c?x:y;return a;}")
example("origin multiple local","CX2004", choose +
        "const int& f(bool c,const int& x){int y=1;auto& a=pick(x,y,c);return a;}")
example("origin inferred transitive", "CX2004",
        "const int& f(bool c,const int& x,const int& y){auto& r=c?x:y;return r;}"
        "const int& g(bool c,const int& x){int y=1;const auto& r=f(c,x,y);return r;}")
example("origin conditional contract","CX2011",
        "[[cx::returns_borrowed_from(1)]] const int& f(const int& a,const int& b,bool c)"
        "{auto& x=c?a:b;return x;}")
example("origin conditional write","CX2008",
        "int f(bool c){int a=1,b=2;const int& x=c?a:b;++b;return x;}")
example("origin conditional last use","",
        "int f(bool c){int a=1,b=2;const int& x=c?a:b;int y=x;++b;return y;}")
example("origin nested scope","CX2004", views +
        'int f(sv out,bool c){sv r;{std::string s="x";r=c?out:sv{s};}return r.empty();}')
example("origin top conditional", "CX2003", vector2 +
        "const auto& r=flag?a[0]:b[0];a.clear();return r;}")
example("origin bottom conditional", "CX2003", vector2 +
        "const auto& r=flag?a[0]:b[0];b.clear();return r;}")
example("origin nonowner rebind", "", views +
        'int f(){std::string a="x",b="y";sv r=a;r=b;a.clear();return r.empty();}')
example("origin branch retained", "CX2003", views +
        'int f(bool c){std::string a="x",b="y";sv r=a;if(c)r=b;a.clear();return r.empty();}')
example("origin branch alternate", "CX2003", views +
        'int f(bool c){std::string a="x",b="y";sv r=a;if(c)r=b;b.clear();return r.empty();}')
example("origin branch all reassigned", "", views +
        'int f(bool c){std::string a="x",b="y",d="z";sv r=a;if(c)r=b;else r=d;a.clear();return r.empty();}')
example("origin loop zero", "CX2003", views +
        'int f(bool c){std::string a="x",b="y";sv r=a;while(c){r=b;c=false;}a.clear();return r.empty();}')
example("origin copy survives rebind", "CX2003", views +
        'int f(){std::string a="x",b="y";sv r=a;sv old=r;r=b;a.clear();return old.empty();}')
example("origin copy unaffected", "", views +
        'int f(){std::string a="x",b="y";sv r=a;sv old=r;r=b;b.clear();return old.empty();}')
example("origin swap nullable", "CX2005", "#include <optional>\n#include <utility>\n"
        "int f(std::optional<int>a){if(!a)return 0;std::optional<int>b;std::swap(a,b);return *a;}")
example("origin swap rhs", "CX2003", vector2 + "const auto& r=b[0];a.swap(b);return r;}")
example("origin swap both", "CX2003", vector2 + "const auto& r=b[0];std::swap(a,b);return r;}")
example("origin member offset", "CX2004",
        "struct S{[[cx::returns_borrowed_from(2)]] const int& f(const int& a,const int& b)const{return b;}};"
        "const int& run(const S& s,const int& a){int b=7;auto& x=s.f(a,b);return x;}")
example("origin param view", "", views +
        'sv pick(sv a,sv b){return b;}sv f(sv arg){std::string s="abc";sv r=pick(s,arg);return r;}')
example("origin temporary in non-source", "", views +
        'sv pick(sv a,sv b){return b;}sv f(sv arg){sv r=pick(std::string("abc"),arg);return r;}')
example("origin temporary in source", "CX2004", views +
        'sv pick(sv a,sv b){return b;}sv f(sv arg){sv r=pick(arg,std::string("abc"));return r;}')

# Every exceptional path enters each viable handler with the effects of
# its evaluated prefix. A normal return from a try block cannot reach a catch.
example("edges caught invalidation", "CX2003", vector2 +
        "const int& r=a[0];try{a.clear();throw 1;}catch(...){return r;}}")
example("edges second catch", "CX2003", vector2 +
        "const int& r=a[0];try{a.clear();throw 1;}catch(double){return 0;}catch(int){return r;}}")
example("edges nested rethrow", "CX2003", vector2 +
        "const int& r=a[0];try{try{a.clear();throw 1;}catch(...){throw;}}catch(...){return r;}}")
example("edges caught move", "CX2002", views +
        'int f(std::string s){try{auto out=std::move(s);throw 1;}catch(...){return s.empty();}}')
example("edges succeeding call", "CX2003", "#include <vector>\nvoid risky();"
        "int f(){std::vector<int> v{1};auto& r=v[0];try{v.clear();risky();return 0;}"
        "catch(...){return r;}}")
example("edges recover", "", views +
        'int f(std::string s){try{auto out=std::move(s);throw 1;}catch(...){s="restored";}return s.empty();}')
example("edges complete before throw", "", "int f(){int x;try{x=3;throw 1;}catch(...){return x;}}")
example("edges complete before call", "", "void risky();int f(){int x;try{x=3;risky();}catch(...){return x;}return x;}")
example("edges catches independent", "CX2007",
        "int f(bool c){int x;try{if(c)throw 1;throw 1.0;}catch(int){x=2;}catch(double){return x;}return x;}")
example("edges nested caught only", "", "int f(){int x;try{try{throw 1;}catch(...){x=1;}}catch(...){return x;}return x;}")
example("edges unknown returned argument", "CX2004",
        "const int& pick(bool,const int&,const int&);const int& f(bool c,const int& a){int n=2;return pick(c,a,n);}")
example("edges unknown referenced block", "CX2003",
        "#include <vector>\nconst int& choose(const int&,const int&);"
        "int f(){std::vector<int> a{1},b{2};auto& r=choose(a[0],b[0]);b.clear();return r;}")
example("edges opaque value argument", "",
        "const int& pick(bool,const int&);const int& f(bool c,const int& a){return pick(c,a);}")
example("edges annotated forward", "", "[[cx::returns_borrowed_from(2)]] const int& pick(const int&,const int&);"
        "const int& f(const int& a){int b=0;auto& r=pick(b,a);return r;}")
example("edges opaque bad index", "CX2011", "[[cx::returns_borrowed_from(1)]] const int& pick(int,const int&);"
        "const int& f(const int& a){return pick(1,a);}")
example("edges min indirect", "CX2004", "#include <algorithm>\nconst int& f(const int& a){int n=2;auto& r=std::min(a,n);return r;}")
example("edges clamp indirect", "CX2004", "#include <algorithm>\nconst int& f(const int& a,const int& b){int n=2;auto& r=std::clamp(a,b,n);return r;}")
example("edges reference temporary returned", "CX2004", "const int& id(const int&i){return i;}const int& f(){return id(42);}")
example("edges reference extended", "", "int f(){const int& a=42;return a;}")
example("edges reference extended return", "CX2004", "const int& f(){const int& a=42;return a;}")
example("edges reference extended alias", "CX2004", "const int& f(){const int& a=42;auto& b=a;return b;}")
example("edges reference static", "", "const int& f(){static const int x=42;return x;}")
example("edges value temporary return", "CX2004", views + 'sv f(){return std::string("hi");}')
example("edges range from temporary", "CX2004", "#include <vector>\nint f(){auto& r=std::vector<int>{1}[0];return r;}")
example("edges extended owner legitimate", "", "#include <vector>\nint f(){const auto& v=std::vector<int>{1};return v[0];}")
example("edges pointer tied to owner", "CX2003", "#include <vector>\nint f(){std::vector<int> v{1};auto p=v.data();v.clear();[[cx::unsafe]]{return *p;}}")
example("edges pointer reassigned", "", "#include <vector>\nint f(){std::vector<int> v{1},w{1};auto p=v.data();p=w.data();v.clear();[[cx::unsafe]]{return *p;}}")
example("edges use before initialization via alias", "CX2007", "int f(){int x;const int& a=x;return a;}")
example("edges lambda borrowed value escape","CX2006",views+'auto f(){std::string s="abc";sv v=s;return [v]{return v.empty();};}')
example("edges thread borrowed value capture", "CX1015", "#include <thread>\n" + views +
        'void f(){std::string s="abc";sv v=s;std::thread t([v]{(void)v.empty();});t.join();}')

optional = "#include <optional>\nusing Opt=std::optional<int>;"
example("facts and", "", optional + "int f(Opt a,Opt b){if(a && b)return *a+*b;return 0;}")
example("facts or", "", optional + "int f(Opt a,Opt b){if(!a||!b)return 0;return *a+*b;}")
example("facts mixed", "CX2005", optional + "int f(Opt a,Opt b){if(a||b)return *a;return 0;}")
example("facts nested", "", optional + "int f(Opt a,Opt b){if(!(a&&b))return 0;return *a+*b;}")
example("facts loop", "", optional + "int f(Opt a,Opt b){while(a&&b){return *a+*b;}return 0;}")
example("facts alias reset", "CX2005", optional + "int f(Opt a){if(!a)return 0;auto& b=a;b.reset();return *a;}")
example("facts alias assignment", "CX2005", optional + "int f(Opt a){if(!a)return 0;auto& b=a;b=std::nullopt;return *a;}")
example("facts alias present", "", optional + "int f(Opt a){if(!a)return 0;const auto& b=a;return *b;}")
example("facts alias tested", "", optional + "int f(Opt a){const auto& b=a;if(b)return *a;return 0;}")
example("facts alias emplace", "", optional + "int f(Opt a){auto& b=a;b.emplace(1);return *a;}")
example("facts copied optional", "", optional + "int f(Opt a){if(!a)return 0;auto b=a;b.reset();return *a;}")
example("facts nullable parameter", "CX2005", optional + "void reset(Opt&);int f(Opt a){if(!a)return 0;reset(a);return *a;}")
example("facts unchecked empty", "CX2005", optional + "int f(Opt a){if(a){a.reset();return *a;}return 0;}")
example("facts condition changed","CX2005",optional + "int f(Opt a){if(a&&(a.reset(),true))return *a;return 0;}")
example("facts erased vector", "CX2003", vector2 + "const int& r=a[0];std::erase(a,1);return r;}")
example("facts erased by predicate", "CX2003", vector2 + "const int& r=a[0];std::erase_if(a,[](int x){return x==1;});return r;}")
example("facts assigned referent","", "int f(){int x;int& r=x;r=1;return x;}")
example("facts increment uninitialized referent","CX2007", "int f(){int x;int& r=x;++r;return x;}")
example("facts partial write","CX2007","struct S{int a,b;};int f(){S s;auto& r=s.a;r=1;return s.b;}")
example("facts pointer uninitialized indirect", "CX2007","int f(){int x;int* p=&x;[[cx::unsafe]]{return *p;}}")
example("facts alias clear container", "CX2003", vector2 + "auto& alias=a;auto& r=alias[0];alias.clear();return r;}")
example("facts owner range after helper", "CX2003", "#include <vector>\nstd::vector<int>& alias(std::vector<int>& a){return a;}"
        "int f(){std::vector<int> a{1};auto& r=a[0];alias(a).clear();return r;}")
example("facts view escapes throw", "CX2004", views + 'void f(){std::string s="abc";sv r=s;throw r;}')
example("facts pointer escapes throw", "CX2004","void f(){int n=1;throw &n;}")
example("facts safe throw", "", views + 'void f(){std::string s="abc";throw s;}')

# Every call below is ordinary ISO C++. Each invalidating operation has
# a read-only control. The same receiver can be held by a const carrier.
for label,header,owner,change,observe,guard,use,diagnostic in (
    ("optional","#include <optional>\nusing O=std::optional<int>;","O",
     "a.reset();","a.has_value()","if(!a)return 0;","*a","CX2005"),
    ("expected value","#include <expected>\nusing E=std::expected<int,int>;","E",
     "a=std::unexpected(1);","a.has_value()","if(!a)return 0;","*a","CX2005"),
    ("expected error","#include <expected>\nusing E=std::expected<int,int>;","E",
     "a.emplace(1);","a.has_value()","if(a)return 0;","a.error()","CX2005"),
    ("element","#include <vector>\nusing V=std::vector<int>;","V",
     "a.clear();","a.empty()","if(a.empty())return 0;const int& x=a.front();","x","CX2003"),
):
    def effect(name,definition,operation,expected="",suffix=""):
        source=(header+definition+"int f("+owner+"& a){"+guard+operation+"return "+use+";"+suffix+"}")
        example("effects "+label+" "+name,expected,source)

    effect("member","struct R{void update("+owner+"& a)const{"+change+"}};",
           "R r;r.update(a);",diagnostic)
    effect("const input","struct R{void observe(const "+owner+"&);};","R r;r.observe(a);")
    effect("read only","bool inspect("+owner+"& a){return "+observe+";}","(void)inspect(a);")
    effect("constructor","struct R{explicit R("+owner+"& a){"+change+"}};","R r{a};",diagnostic)
    effect("callee exception","struct R{void update("+owner+"& a){"+change+"throw 1;}};",
           "try{R r;r.update(a);}catch(...){",diagnostic,"}return 0;")
    effect("internal reference","struct R{"+owner+"& a;void update()const{"+change+"}};",
           "const R r{a};r.update();",diagnostic)
    holder="struct R{"+owner+"& a;~R(){"+change+"}};"
    effect("scope exit",holder,"{R r{a};}",diagnostic)
    effect("exception exit",holder,"try{R r{a};throw 1;}catch(...){",diagnostic,"}return 0;")
    effect("before cleanup",holder,"R r{a};")
    effect("observing cleanup","struct R{"+owner+"& a;~R(){(void)"+observe+";}};","{R r{a};}")

guard_type = optional + "struct G{Opt& a;~G(){a.reset();}};"
for label,body,code in (
    ("break","while(true){G g{a};break;}return *a;","CX2005"),
    ("continue","do{G g{a};continue;}while(false);return *a;","CX2005"),
    ("before break","while(true){if(c)break;G g{a};return 2;}return *a;",""),
    ("before continue","do{if(c)continue;G g{a};return 0;}while(false);return *a;",""),
    ("inner break","G g{a};while(c){break;}return *a;",""),
    ("inner catch","G g{a};try{throw 1;}catch(...){return *a;}return 0;",""),
    ("prior throw","try{if(c)throw 1;G g{a};return 2;}catch(...){return *a;}",""),
    ("rethrow","try{G g{a};try{throw 1;}catch(...){throw;}}catch(...){return *a;}return 0;","CX2005"),
    ("fresh test","{G g{a};}if(a)return *a;return 0;",""),
    ("other owner","{G g{b};}return *a;",""),
    ("discarded guard","G{a};return *a;","CX2005"),
    ("join","if(c){G g{a};}return *a;","CX2005"),
):
    example("effects "+label,code,guard_type+"int f(Opt& a,Opt& b,bool c){if(!a)return 0;"+body+"}")

example("effects opaque member","CX2005",optional+
        "struct R{void write(Opt&);};int f(Opt& a,R& r){if(!a)return 0;r.write(a);return *a;}")
example("effects argument order","",optional+
        "struct R{void write(Opt&,int);};void f(Opt& a,R& r){if(a)r.write(a,*a);}")
example("effects reference wrapper","CX2005","#include <functional>\n"+optional+
        "void write(std::reference_wrapper<Opt> r){r.get().reset();}"
        "int f(Opt& a){if(!a)return 0;write(std::ref(a));return *a;}")
example("effects carrier const reference","CX2005",optional+
        "struct R{Opt& x;};void update(const R& r){r.x.reset();}"
        "int f(Opt& a){if(!a)return 0;R r{a};update(r);return *a;}")
example("effects throw on return","CX2005",optional+
        "struct R{Opt& a;~R()noexcept(false){a.reset();throw 1;}};"
        "int f(Opt& a){if(!a)return 0;try{R r{a};return *a;}catch(...){return *a;}}")
example("effects second field","CX2005",optional+
        "struct R{Opt& x;Opt& y;~R(){y.reset();}};"
        "int f(Opt& a,Opt& b){if(!a)return 0;{R r{b,a};}return *a;}")
example("effects untouched field","",optional+
        "struct R{Opt& x;Opt& y;~R(){y.reset();}};"
        "int f(Opt& a,Opt& b){if(!a)return 0;{R r{a,b};}return *a;}")
example("effects check argument","CX2005",optional+"void set(int&);void f(Opt a){set(*a);}")
example("effects write payload","",optional+
        "void set(int&);int f(Opt& a){if(!a)return 0;set(*a);return *a;}")
example("effects write element","","#include <vector>\n"
        "void set(int& x){x=42;}int f(std::vector<int>& v){if(v.size()<2)return 0;"
        "const int& x=v[0];set(v[1]);return x;}")
example("effects throwing emplace","CX2005","#include <optional>\n"
        "struct T{T(int){throw 1;}};int f(std::optional<T>& a){if(!a)return 0;"
        "try{a.emplace(2);}catch(...){(void)*a;return 1;}return 0;}")
example("effects checked error assignment","","#include <expected>\n"
        "int f(std::expected<int,int> a){a=std::unexpected(1);return a.error();}")
example("effects error replacement","CX2005","#include <expected>\n"
        "int f(std::expected<int,int> a){a=std::unexpected(1);return *a;}")
example("effects wrong field","CX2005",optional+
        "struct R{Opt x,y;};int f(R& r){if(r.x)return *r.y;return 0;}")
example("effects both fields","",optional+
        "struct R{Opt x,y;};int f(R& r){if(r.x&&r.y)return *r.x+*r.y;return 0;}")
example("effects wrong error field","CX2005","#include <expected>\n"
        "struct R{std::expected<int,int> x,y;};int f(R& r){if(!r.x)return r.y.error();return 0;}")
example("effects wrong index","CX2005",array_header+optional+
        "int f(std::array<Opt,2>& a){if(a[0])return *a[1];return 0;}")
example("effects same index","",array_header+optional+
        "int f(std::array<Opt,2>& a){if(a[0])return *a[0];return 0;}")
example("effects stable index","",array_header+optional+
        "int f(std::array<Opt,2>& a,unsigned i){if(i<2&&a[i])return *a[i];return 0;}")
example("effects changed index","CX2005",array_header+optional+
        "int f(std::array<Opt,2>& a,unsigned i){if(i<1&&a[i]){++i;return *a[i];}return 0;}")
identity = optional + "Opt& pick(Opt& x,Opt& y){return y;}"
example("effects selected argument","",identity+"int f(Opt a,Opt b){if(pick(a,b))return *b;return 0;}")
example("effects other argument","CX2005",identity+"int f(Opt a,Opt b){if(pick(a,b))return *a;return 0;}")
example("effects conditional result","CX2005",optional+
        "Opt& pick(Opt& x,Opt& y,bool c){return c?x:y;}"
        "int f(Opt a,Opt b,bool c){if(pick(a,b,c))return *a;return 0;}")

example("effects alias through receiver","CX2005",optional+
        "struct R{Opt& a;void drop()const{a.reset();}};"
        "int f(Opt& a){const R r{a};if(!r.a)return 0;r.drop();return *r.a;}")
example("effects changed index by const call","CX2005",array_header+optional+
        "struct R{void inc(unsigned& i)const{++i;}};"
        "int f(unsigned i,const R& r,std::array<Opt,2>& a){if(i==0&&a[i]){r.inc(i);return *a[i];}return 0;}")
example("effects discarded via comma","CX2005",guard_type+
        "int f(Opt& a){if(!a)return 0;(G{a},0);return *a;}")
example("effects temporary argument","CX2005",guard_type+
        "void observe(const G& g){(void)g.a.has_value();}"
        "int f(Opt& a){if(!a)return 0;observe(G{a});return *a;}")
example("effects before temporary cleanup","",guard_type+
        "int f(Opt& a){if(!a)return 0;return (G{a},*a);}")
example("effects constructor stored second","CX2005",optional+
        "struct R{Opt& ref;R(int,Opt& a):ref(a){}~R(){ref.reset();}};"
        "int f(Opt& a){if(!a)return 0;{R r(2,a);}return *a;}")
example("effects retained sibling","",optional+
        "struct S{Opt a,b;};int f(S& s){if(!s.a)return 0;s.b.emplace(1);return *s.a;}")
example("effects nested unchecked","CX2005",optional+
        "int f(std::optional<Opt> a){if(a)return **a;return 0;}")
example("effects nested checked","",optional+
        "int f(std::optional<Opt> a){if(a&&*a)return **a;return 0;}")
example("effects nested emplacement","",optional+
        "int f(std::optional<Opt> a){if(!a)return 0;a->emplace(2);return **a;}")
example("effects forwarded write","CX2005",optional+
        "Opt& pick(const Opt&,Opt& a){return a;}void change(Opt& a){a.reset();}"
        "int f(Opt& a,Opt& b){if(!a)return 0;change(pick(b,a));return *a;}")
example("effects access mutator","CX2005",optional+
        "Opt& pick(Opt& a){a.reset();return a;}int f(Opt& a){if(a)return *pick(a);return 0;}")
example("effects regained alias","",optional+
        "void change(Opt&);int f(Opt& a){auto& alias=a;if(!alias)return 0;"
        "change(alias);if(alias)return *alias;return 0;}")
example("effects getter and transform","","#include <expected>\n"
        "int f(std::expected<int,int> a){if(!a)return a.error();"
        "auto x=a.transform([](int i){return i;});if(x)return *x;return x.error();}")
example("effects nested error assignment","","#include <expected>\n"
        "struct R{std::expected<int,int> a;};int f(R& r){r.a=std::unexpected(1);return r.a.error();}")
example("effects unique pointer","CX2005","#include <memory>\nusing P=std::unique_ptr<int>;"
        "struct R{void reset(P& a){a.reset();}};int f(P& a){if(!a)return 0;R r;r.reset(a);return *a;}")

# The standard library promotes storage. A similar user declaration does not.
meta = "#include <meta>\n"
def promotion(name,code,body):
    example("static promotion "+name,code,meta+body,"-freflection")

promotion("annotations","",
          "struct Tag{int v;};struct Holder{[[=Tag{4}]] int field;};"
          "template<auto M,class T> consteval auto annotations(){"
          "return std::define_static_array(std::meta::annotations_of_with_type(M,^^T));}"
          "constexpr auto values=annotations<^^Holder::field,Tag>();static_assert(values.size()==1);")
promotion("fixed array","","#include <array>\n"
          "consteval auto f(){return std::define_static_array(std::array{2,5});}"
          "static_assert(f().size()==2);")
promotion("empty array","","#include <array>\n"
          "consteval auto f(){return std::define_static_array(std::array<int,0>{});}"
          "static_assert(f().empty());")
promotion("vector","","#include <vector>\n"
          "consteval auto f(){std::vector<int> v{1,2};return std::define_static_array(v);}"
          "static_assert(f().size()==2);")
promotion("bound","","#include <vector>\n"
          "consteval auto f(){auto r=std::define_static_array(std::vector<int>{1,2});return r;}"
          "static_assert(f().size()==2);")
promotion("string","","#include <string>\n"
          "consteval auto f(){return std::define_static_string(std::string(\"abc\"));}"
          "constexpr auto result=f();static_assert(result!=nullptr);")
promotion("local string","","#include <string>\n"
          "consteval auto f(){std::string s=\"abc\";return std::define_static_string(s);}"
          "constexpr auto result=f();static_assert(result!=nullptr);")
promotion("object","","struct Item{int v;};consteval auto f(){return std::define_static_object(Item{2});}"
          "constexpr auto result=f();static_assert(result!=nullptr);")
promotion("local object","","struct Item{int v;};consteval auto f(){Item i{7};return std::define_static_object(i);}"
          "constexpr auto result=f();static_assert(result!=nullptr);")
promotion("same name","CX2004","#include <span>\n#include <array>\n"
          "namespace local{template<class R> consteval auto define_static_array(R&& r){"
          "return std::span<const int>(r);}}"
          "consteval auto f(){return local::define_static_array(std::array{1,2});}")
promotion("ordinary temporary","CX2004","#include <span>\n#include <array>\n"
          "consteval auto f(){return std::span<const int>(std::array{1,2});}")
promotion("ordinary local","CX2004","#include <span>\n#include <array>\n"
          "consteval auto f(){std::array<int,2> a{};return std::span<const int>(a);}")
promotion("unchecked input","CX1003","#include <array>\n"
          "consteval auto f(const int* p){return std::define_static_array(std::array{*p});}")
promotion("unchecked result","CX1003","int f(){auto p=std::define_static_object(1);return *p;}")
promotion("alternative local","CX2004","#include <span>\n#include <vector>\n"
          "consteval auto f(bool c){std::vector<int> a{1,2};if(c)return std::define_static_array(a);"
          "return std::span<const int>(a);}")

# A self-derived rebind reads the old slot before replacing its loan.
slice_view = "#include <string_view>\n#include <string>\nusing Text=std::string_view;"
example("rebinding static slice","",slice_view+'Text f(){Text v="abc";v=v.substr(1);return v;}')
example("rebinding external slice","",slice_view+
        'Text f(Text text){Text v=text;v=v.substr(1);return v;}')
example("rebinding local slice","CX2004",slice_view+
        'Text f(){std::string s="abc";Text v=s;v=v.substr(1);return v;}')
example("rebinding branch local","CX2004",slice_view+
        'Text f(bool b,Text other){std::string s="abc";Text v=other;if(b)v=s;v=v.substr(1);return v;}')
example("rebinding replacement","",slice_view+
        'Text f(Text other){std::string s="abc";Text v=s;v=other;return v;}')
example("rebinding struct","",slice_view+
        'struct D{Text key;int n;constexpr D count(int x)const{auto f=*this;f.n=x;return f;}};'
        'consteval D f(){D d{"name",0};d=d.count(3);return d;}static_assert(f().n==3);')
example("rebinding struct local","CX2004",slice_view+
        'struct D{Text key;int n;D count(int x)const{auto f=*this;f.n=x;return f;}};'
        'D f(){std::string s="abc";D d{s,0};d=d.count(3);return d;}')
example("rebinding reference storage","CX2004",slice_view+
        'const Text& f(){Text v="abc";v=v.substr(1);return v;}')
example("rebinding split field","CX2004",slice_view+
        'struct D{Text key;int n;};D f(){std::string s="abc";D d{s,0};return d;}')
example("rebinding captureless","",slice_view+
        'Text f(){return [](){return Text("abc");}();}')
example("rebinding generic captureless","",slice_view+
        'struct D{Text key;int n;};D f(){return []<int N=3>(){return D{"abc",N};}();}')
example("rebinding closure argument","CX2004",slice_view+
        'Text f(){return [](Text x){return x;}(std::string("abc"));}')
example("rebinding closure storage","CX2004",slice_view+
        'Text f(){return [s=std::string("abc")](){return Text(s);}();}')
example("rebinding captured local","CX2004",slice_view+
        'Text f(){std::string s="abc";return [&](){return Text(s);}();}')

# Borrowed standard views must retain their owners as they pass through
# adaptors and iterators. A view that owns its input has no such loan.
adaptors = "#include <ranges>\n#include <vector>\nusing V=std::vector<int>;"
example("range reverse iterator", "CX2003", adaptors +
        "int f(){V v{3};auto it=v.rbegin();v.clear();return *it;}")
example("range moved iterator", "CX2003", adaptors +
        "int f(){V v{3};auto it=std::make_move_iterator(v.begin());v.resize(8);return *it;}")
example("range ref view", "CX2003", adaptors +
        "int f(){V v{3};auto r=std::views::all(v);v.clear();return r.front();}")
example("range ref view return", "CX2004", adaptors +
        "auto f(){V v{3};return std::views::all(v);}")
example("range filter return", "CX2004", adaptors +
        "auto f(){V v{3};return v | std::views::filter([](int x){return x>0;});}")
example("range filter chain", "CX2003", adaptors +
        "int f(){V v{3};auto r=v|std::views::filter([](int x){return x>0;})|std::views::take(1);"
        "v.clear();return r.front();}")
example("range filter alive", "", adaptors +
        "int f(){V v{3};auto r=v|std::views::filter([](int x){return x>0;});return r.front();}")
example("range transformed return", "CX2004", adaptors +
        "auto f(){V v{3};auto r=v | std::views::transform([](int n){return n+1;});return r;}")
example("range iterators into locals", "CX2004", adaptors +
        "auto f(){V v{1,2};return std::ranges::subrange(v.begin(),v.end());}")
example("range iterator after view owner's destruction", "CX2004", adaptors +
        "auto f(){V v{3};auto a=v|std::views::filter([](int x){return x>0;});return a.begin();}")
example("range pipeline retains all inputs", "CX2003", adaptors +
        "int f(){V a{1},b{2};auto z=std::views::zip(a,b);b.clear();return std::get<1>(z.front());}")
example("range ref parameter", "", adaptors + "auto f(V& v){return std::views::all(v);}")
example("range owned", "", adaptors +
        "auto f(){return std::views::all(V{1});}")
example("range owned take", "", adaptors + "auto f(){return V{1}|std::views::take(1);}")
example("range generated", "", adaptors + "auto f(){auto v=std::views::iota(0,4);return v|std::views::take(2);}")
example("range literal full", "", adaptors +
        "int f(){V v{1};auto r=std::views::all(v);int n=r.front();v.clear();return n;}")
example("range invalidation append", "CX2003", adaptors +
        "int f(){V v{1,2};const int& x=v.front();v.append_range(V{4});return x;}")
example("range invalidation assign", "CX2003", adaptors +
        "int f(){V v{1,2};const int& x=v.front();v.assign_range(V{4});return x;}")
example("range invalidation insert", "CX2003", adaptors +
        "int f(){V v{1,2};const int& x=v.front();v.insert_range(v.begin(),V{4});return x;}")
example("range resize overwrite", "CX2003", views +
        'int f(){std::string s="abc";sv v=s;s.resize_and_overwrite(30,[](char*,std::size_t){return 0;});return v[0];}')
example("range span duplicate", "CX2001", "#include <span>\nint f(){int a[2]={};std::span<int> x(a),y(a);return x[0]+y[1];}")
example("range span const copy", "", "#include <span>\nint f(){int a[2]={};std::span<const int> x(a),y(a);return x[0]+y[1];}")
example("range span copy moved", "", "#include <span>\nint f(){int a[2]={};std::span<int> x(a);auto y=x;return y[0];}")
example("range span writable subspan", "CX2001", "#include <span>\nint f(){int a[2]={};std::span<int> x(a);auto y=x.subspan(0);return y[0]+x[0];}")
example("range span mutate owner", "CX2008", "#include <span>\nint f(){int a[2]={};std::span<const int> r(a);a[0]=42;return r[0];}")
example("range span read through owner", "CX2001", "#include <span>\nint f(){int a[2]={};std::span<int> r(a);int n=a[0];return r[1]+n;}")
example("range borrow receiver", "CX2004", "struct S{int x;const int& get(bool m,const int& y){return m?x:y;}};"
        "const int& f(bool m,const int& y){S s{3};return s.get(m,y);}")
example("range borrow receiver explicit", "CX2011",
        "struct S{int x;[[cx::returns_borrowed_from(1)]]const int& get(const int& y){return x;}};")
example("range borrow excludes receiver", "", "struct S{int x;const int& get(const int& y){return y;}};"
        "const int& f(const int& y){S s{3};return s.get(y);}")
example("range member only", "CX2004", "struct S{int x;const int& get(){return x;}};"
        "const int& f(){S s{3};return s.get();}")

# A new wrapper does not extend the lifetime of a reference, nor does
# passing it by value to a new thread make the referenced state shared.
compound = "#include <tuple>\n#include <functional>\n#include <optional>\n#include <string_view>\n#include <string>\nusing R=std::reference_wrapper<int>;"
example("wrapped pair", "CX2004", compound +
        "auto f(){int x=1,y=2;return std::pair<int&,int&>{x,y};}")
example("wrapped tie", "CX2004", compound + "auto f(int& x){int y=2;return std::tie(x,y);}")
example("wrapped make tuple", "CX2004", compound + "auto f(int x){return std::make_tuple(std::ref(x));}")
example("wrapped tuple by value", "", compound + "auto f(int x){return std::make_tuple(x);}")
example("wrapped pair value and ref", "", compound +
        "auto f(int& x){int y=2;return std::pair<int,int&>{y,x};}")
example("wrapped tuple value and ref", "", compound + "auto f(int& x){return std::make_tuple(1,std::ref(x));}")
example("wrapped loan from parameter", "", compound + "auto f(int& x){return std::tie(x);}")
example("wrapped temporary into tuple", "CX2004", compound + "auto f(){return std::forward_as_tuple(std::string(1,'a'));}")
example("wrapped optional ref", "CX2004", compound + "auto f(){int n=0;return std::optional<R>(n);}")
example("wrapped optional owning", "", compound + "auto f(){int n=0;return std::optional<int>(n);}")
example("wrapped optional view", "CX2004", compound +
        "auto f(){std::string a(4,'c');return std::optional<std::string_view>(a);}")
example("wrapped pair view", "CX2004", compound +
        "auto f(){std::string a(4,'c');return std::pair<int,std::string_view>{0,a};}")
example("wrapped optional invalidated", "CX2003", compound +
        "int f(){std::string a(4,'c');auto q=std::make_optional(std::string_view(a));a.clear();return q.value()[0];}")
example("wrapped pair invalidated", "CX2003", compound +
        "int f(){std::string a(4,'c');auto q=std::pair<int,std::string_view>{0,a};a.clear();return q.second[0];}")
example("wrapped aggregate reference", "CX2004", "struct R{int& r;};R f(){int x=0;return {x};}")
example("wrapped aggregate own value", "", "struct R{int r;};R f(){int x=0;return {x};}")
example("wrapped aggregate parameter", "", "struct R{int x;int& r;};R f(int& a){int v=0;return {v,a};}")
example("wrapped aggregate named", "CX2004", "struct R{int& r;};R f(){int x=0;R w{x};return w;}")
example("wrapped aggregate nested", "CX2004", "struct R{int& r;};struct S{R t;};S f(){int x=0;return {{x}};}")
example("wrapped array of references", "CX2004", compound + "\n#include <array>\n" +
        "auto f(){int n=1;return std::array<R,1>{std::ref(n)};}")
example("wrapped lambda chain", "CX2006", "auto f(){int x=0;auto a=[&]{return x;};return [a]{return a();};}")
example("wrapped lambda safe chain", "", "auto f(){int x=0;auto a=[x]{return x;};return [a]{return a();};}")
example("wrapped callback into thread", "CX1015", "#include <thread>\n"
        "void f(){int x=0;auto a=[&]{++x;};std::thread t([a]{a();});t.join();}")
example("wrapped reference in thread", "CX1015", "#include <thread>\n"
        "struct R{int& r;};void f(){int x=0;R s{x};std::thread t([s]{++s.r;});t.join();}")
example("wrapped pointer in thread", "CX1015", "#include <thread>\n"
        "struct R{int* r;};void f(){int x=0;R s{&x};std::thread t([s]{(void)s.r;});t.join();}")
example("wrapped ref a bind", "CX1015", "#include <functional>\n#include <thread>\n"
        "void add(int& n){n++;}void f(){int x=0;auto cb=std::bind_front(add,std::ref(x));std::thread t(cb);t.join();}")
example("wrapped nested borrow in optional", "CX1015", "#include <thread>\n" + compound +
        "void f(){int x=0;std::optional<R> a(x);std::thread t([a]{(void)a.has_value();});t.join();}")
example("wrapped view in async", "CX1015", "#include <future>\n" + adaptors +
        "void f(){V x{3};auto v=std::views::all(x);auto ret=std::async([v]{return v.front();});ret.wait();}")
example("wrapped lambda stored in view", "CX2006", adaptors +
        "auto f(V& v){int y=1;return v | std::views::filter([&](int x){return x>y;});}")
example("wrapped lambda by value in view", "", adaptors +
        "auto f(V& v){int y=1;return v | std::views::filter([y](int x){return x>y;});}")
example("wrapped owning view ref capture", "CX2006", adaptors +
        "auto f(){int y=1;return V{1} | std::views::filter([&](int x){return x>y;});}")
example("wrapped returned view ref wrapper", "CX2004", compound +
        "struct R2{const std::string_view v;};R2 f(){std::string s(3,'a');return {s};}")

# A filter iterator stores a pointer to its parent even when the underlying
# vector is still alive. Iterators into borrowed views can outlive the view.
live_view = "auto r=v|std::views::filter([](int n){return n>0;});"
example("parents filter iterator", "CX2004", adaptors + "auto f(V& v){" + live_view + "return r.begin();}")
example("parents filter iterator copied", "CX2004", adaptors + "auto f(V& v){" + live_view + "auto i=r.begin();return i;}")
example("parents filter element reference", "", adaptors + "int& f(V& v){" + live_view + "return r.front();}")
example("parents ref view iterator", "", adaptors + "auto f(V& v){auto r=std::views::all(v);return r.begin();}")
example("parents reverse iterator", "", adaptors + "auto f(V& v){auto r=std::views::reverse(v);return r.begin();}")
example("parents transform iterator", "CX2004", adaptors +
        "auto f(V& v){auto r=v|std::views::transform([](int n){return n+1;});return r.begin();}")
example("parents dangling temporary", "CX2004", adaptors +
        "auto f(V& v){return std::views::filter(v,[](int n){return n>0;}).begin();}")
example("parents lifetime inner", "CX2004", adaptors +
        "auto f(V& v){" + live_view + "decltype(r.begin()) i;{auto s=r;i=s.begin();}return *i;}")
example("parents filter local use", "", adaptors +
        "int f(V& v){" + live_view + "auto i=r.begin();return *i;}")
example("parents filter local after invalidation", "CX2003", adaptors +
        "int f(V& v){" + live_view + "auto i=r.begin();v.clear();return *i;}")
example("parents filter copy returned", "", adaptors +
        "auto f(V& v){" + live_view + "return r;}")
example("parents alias after closure", "CX2004", adaptors +
        "auto f(V& v){" + live_view + "auto& rr=r;return rr.begin();}")
example("parents transformed take iterator", "CX2004", adaptors +
        "auto f(V& v){auto r=v|std::views::transform([](int n){return n+1;})|std::views::take(1);return r.begin();}")
example("parents owning iteration", "CX2004", adaptors +
        "auto f(){auto r=std::views::all(V{2});return r.begin();}")
example("parents count local", "", adaptors +
        "auto f(){auto r=std::views::iota(1,10);return r.begin();}")
example("parents borrowed subrange", "", adaptors +
        "auto f(V& v){auto r=std::ranges::subrange(v.begin(),v.end());return r.begin();}")
example("parents stored function", "CX2006", "#include <functional>\n"
        "auto f(){int n=0;std::function<int()> a=[&]{return ++n;};return a;}")
example("parents returned function", "CX2006", "#include <functional>\n"
        "std::function<int()> f(){int n=0;return [&]{return ++n;};}")
example("parents copied function", "CX2006", "#include <functional>\n"
        "auto f(){int n=0;std::function<int()> a=[&]{return ++n;};auto b=a;return b;}")
example("parents returned function value", "", "#include <functional>\n"
        "std::function<int()> f(){int n=0;return [n]{return n;};}")
example("parents erasure thread", "CX1015", "#include <functional>\n#include <thread>\n"
        "void f(){int n=0;std::function<void()> a=[&]{++n;};std::thread t(a);t.join();}")
example("parents named lambda returned through function", "CX2006", "#include <functional>\n"
        "std::function<int()> f(){int n=0;auto a=[&]{return n;};return a;}")
example("parents reinitialize callback", "", "#include <functional>\n"
        "std::function<int()> f(){int n=1;std::function<int()> a=[&]{return n;};a=[]{return 2;};return a;}")
example("parents conditionally replaced", "CX2006", "#include <functional>\n"
        "std::function<int()> f(bool b){int n=1;std::function<int()> a=[&]{return n;};if(b)a=[]{return 2;};return a;}")
example("parents escape outer", "CX2006", "#include <functional>\n"
        "int f(){std::function<int()> a;{int n=2;a=[&]{return n;};}return a();}")
example("parents safe local lambda", "", "#include <functional>\n"
        "int f(){int n=1;std::function<int()> a=[&]{return n;};return a();}")

# A function_ref stores a reference to its callable object. Copying
# the captures into a local closure does not extend the closure's life.
fn_view = "#include <functional>\n#include <utility>\nusing F=std::function_ref<int()>;"
def callable_test(name, code, source):
    example("callable view "+name, code, fn_view+source)

example("constant address function","",
        "int target();inline int work(){return 3;}struct Job{int get()const{return 1;}};"
        "static_assert(nullptr!=&target && &work!=nullptr && &Job::get!=nullptr);")
example("constant address reference","","extern int value;constexpr auto& alias=value;"
        "static_assert(&alias!=nullptr);static_assert(static_cast<int*>(nullptr)==nullptr);")
callable_test("function","","int work(){return 4;}F f(){return work;}")
callable_test("named function pointer","","int work(){return 4;}F f(){auto p=&work;return p;}")
callable_test("reference input","","F f(F input){return input;}")
callable_test("copied input","","F f(F input){F next=input;return next;}")
callable_test("local invocation","",
              "int f(){int n=2;auto task=[n]{return n;};F next=task;return next();}")
callable_test("local closure","CX2004","F f(int n){auto task=[n]{return n;};return task;}")
callable_test("saved closure","CX2004","F f(int n){auto task=[n]{return n;};F next=task;return next;}")
callable_test("temporary closure","CX2004","F f(int n){return [n]{return n;};}")
callable_test("saved temporary closure","CX2004","int f(int n){F task=[n]{return n;};return task();}")
fn_object = "struct Task{int n;int operator()()const{return n;}int get()const{return n;}};"
callable_test("caller object","",fn_object+"F f(Task& input){return input;}")
callable_test("local object","CX2004",fn_object+"F f(int n){Task t{n};return t;}")
callable_test("object parameter","CX2004",fn_object+"F f(Task t){return t;}")
fn_constant = fn_object+"struct Read{int operator()(const Task& t)const{return t.n;}" \
              "int operator()(Task*)const{return 2;}};"
callable_test("free function constant","",
              "int work(){return 3;}F f(){return F(std::cw<&work>);}")
callable_test("member pointer constant","",fn_object+
              "F f(Task& t){return F(std::cw<&Task::get>,t);}")
callable_test("member pointer local","CX2004",fn_object+
              "F f(){Task t{4};return F(std::cw<&Task::get>,t);}")
callable_test("constant function","","struct Fixed{int operator()()const{return 3;}};"
              "F f(){return F(std::cw<Fixed{}>);}")
callable_test("constant caller object","",fn_constant+"F f(Task& t){return F(std::cw<Read{}>,t);}")
callable_test("constant local object","CX2004",fn_constant+"F f(){Task t{4};return F(std::cw<Read{}>,t);}")
callable_test("constant local pointer","CX2004",fn_constant+"F f(){Task t{4};return F(std::cw<Read{}>,&t);}")
callable_test("constant saved object","CX2004",fn_constant+"F f(){Task t{4};F r(std::cw<Read{}>,t);return r;}")
fn_borrowed = "struct Task{int& n;int operator()()const{return n;}};"
callable_test("borrowed local","CX2004",fn_borrowed+"F f(int& n){Task t{n};return t;}")
callable_test("borrowed saved","CX2004",fn_borrowed+"F f(int& n){Task t{n};F next=t;return next;}")
callable_test("borrowed object parameter","CX2004",fn_borrowed+"F f(Task t){F next=t;return next;}")
callable_test("borrowed caller","",fn_borrowed+"F f(Task& t){return t;}")
callable_test("borrowed temporary","CX2004",fn_borrowed+"F f(int& n){return Task{n};}")

callable_test("borrowed replacement","",fn_borrowed+"F f(Task t,F source){F next=t;next=source;return next;}")
callable_test("borrowed branch","CX2004",fn_borrowed+
              "F f(Task t,F source,bool b){F next=source;if(b)next=F(t);return next;}")
callable_test("borrowed copied","CX2004",fn_borrowed+"F f(Task t){F first=t;F second=first;return second;}")
callable_test("borrowed exception","CX2004",fn_borrowed+"void f(Task t){F next=t;throw next;}")

# [optional.ref.assign] and [optional.ref.swap] replace bindings. A copy
# retains the previous value, and a reference names the original slot.
ref_header = "#include <optional>\n#include <utility>\nusing R=std::optional<int&>;\n"
def optional_ref_case(name, code, source, header=""):
    example("optional reference "+name, code, header+ref_header+source)

for name, code, body in [
        ("emplace local", "CX2004", "R r(n);r.emplace(x);return r;"),
        ("emplace caller", "", "R r(x);r.emplace(n);return r;"),
        ("copy retained", "", "R r(n);R old=r;r.emplace(x);return old;"),
        ("copy local", "CX2004", "R r(x);R old=r;r.emplace(n);return old;"),
        ("alias writes", "CX2004", "R r(n);R& a=r;a.emplace(x);return r;"),
        ("alias repaired", "", "R r(x);R& a=r;a.emplace(n);return r;"),
        ("alias reads", "CX2004", "R r(n);R& a=r;r.emplace(x);return a;"),
        ("alias copied", "", "R r(x);R& a=r;r.emplace(n);R other=a;return other;"),
        ("alias assigned", "CX2004", "R r(n);R& a=r;a=x;return r;"),
        ("alias assignment repairs", "", "R r(x);R& a=r;a=n;return r;"),
        ("alias cleared", "", "R r(x);R& a=r;a.reset();return r;"),
        ("empty", "", "R r(x);r.reset();return r;"),
        ("null assignment", "", "R r(x);r=std::nullopt;return r;"),
        ("null alias", "", "R r(x);R& a=r;a=std::nullopt;return r;"),
        ("exchange old local", "CX2004", "R r(x);return std::exchange(r,n);"),
        ("exchange old caller", "", "R r(n);return std::exchange(r,x);"),
        ("exchange named local", "CX2004", "R r(x);auto old=std::exchange(r,n);return old;"),
        ("exchange named caller", "", "R r(n);auto old=std::exchange(r,x);return old;"),
        ("exchange new local", "CX2004", "R r(n);std::exchange(r,x);return r;"),
        ("exchange new caller", "", "R r(x);std::exchange(r,n);return r;"),
        ("exchange saved null", "CX2004", "R r(x);return std::exchange(r,std::nullopt);"),
        ("exchange now empty", "", "R r(x);std::exchange(r,std::nullopt);return r;"),
        ("exchange restore", "CX2004", "R r(x);r=std::exchange(r,std::nullopt);return r;"),
        ("exchange restores caller", "", "R r(n);r=std::exchange(r,x);return r;"),
        ("exchange alias", "CX2004", "R r(n);R& a=r;std::exchange(a,x);return r;"),
        ("exchange alias repaired", "", "R r(x);R& a=r;std::exchange(a,n);return r;"),
        ("swap empty", "", "R r(x);R s;r.swap(s);return r;"),
        ("swap to empty", "CX2004", "R r(x);R s;r.swap(s);return s;"),
        ("field", "CX2004", "struct H{R a;};H h{n};h.a.emplace(x);return h.a;"),
        ("field sibling", "CX2004", "struct H{R a,b;};H h{n,x};h.a.emplace(n);return h.b;"),
        ("self", "CX2004", "R r(x);if(r)r.emplace(*r);return r;")]:
    optional_ref_case(name,code,"R f(int& n){int x=1;"+body+"}")

for name, action in [("member", "r.swap(s);"), ("reverse member", "s.swap(r);"),
                     ("free", "std::swap(r,s);"), ("reverse free", "std::swap(s,r);"),
                     ("ranges", "std::ranges::swap(r,s);")]:
    optional_ref_case(name+" local","CX2004","R f(int& n){int x=1;R r(n),s(x);"+action+"return r;}")
    optional_ref_case(name+" caller","","R f(int& n){int x=1;R r(x),s(n);"+action+"return r;}")

for name, code, body in [
        ("nested local", "CX2004", "auto f(int& n){R r(n);return std::optional<R&>(r);}"),
        ("nested input", "", "auto f(R& r){return std::optional<R&>(r);}"),
        ("nested alias", "CX2004", "auto f(int& n){R r(n);R& a=r;return std::optional<R&>(a);}"),
        ("nested slot", "CX2004", "auto f(int& n){R r(n);std::optional<R&> q(r);return q;}"),
        ("nested new local", "CX2004", "auto f(int& n,R& input){R r(n);std::optional<R&> q(input);"
                                         "q.emplace(r);return q;}"),
        ("nested restored", "", "auto f(int& n,R& input){R r(n);std::optional<R&> q(r);"
                                 "q.emplace(input);return q;}"),
        ("record target", "CX2004", "auto f(int& n){struct T{int& x;};T v{n};return std::optional<T&>(v);}"),
        ("pointer slot", "CX2004", "auto f(int& n){int* p=&n;return std::optional<int*&>(p);}"),
        ("pointer input", "", "auto f(int*& p){return std::optional<int*&>(p);}"),
        ("assigned field", "CX2004", "R f(int& n){struct H{R a;};int x=1;H h{n};h.a=x;return h.a;}"),
        ("conditional alias", "CX2011", "R f(int& n,bool b){int x=1;R r(n);R s(n);R& a=b?r:s;"
                                        "a.emplace(x);return r;}"),
        ("scope", "CX2004", "R f(int& n){R r(n);{int x=1;r.emplace(x);}return r;}"),
        ("parameter", "CX2004", "void f(R& r){int x=1;r.emplace(x);}"),
        ("parameter by value", "CX2004", "void f(R& r,int x){r.emplace(x);}"),
        ("parameter caller", "", "void f(R& r,int& x){r.emplace(x);}"),
        ("parameter assigned", "CX2004", "void f(R& r){int x=1;r=x;}"),
        ("parameter copy", "CX2004", "void f(R& r){int x=1;R q(x);r=q;}"),
        ("parameter exchange", "CX2004", "void f(R& r){int x=1;std::exchange(r,x);}"),
        ("parameter swap", "CX2004", "void f(R& r){int x=1;R local(x);std::swap(r,local);}"),
        ("wrapper alias local", "CX2004", "R& f(int& x){R r(x);R& a=r;return a;}"),
        ("wrapper alias input", "", "R& f(R& r){R& a=r;return a;}"),
        ("rebind read", "", "int f(int& n){R r;r.emplace(n);return *r;}"),
        ("exchange read", "", "int f(int& n){R r;std::exchange(r,n);return *r;}"),
        ("reset read", "CX2005", "int f(int& n){R r(n);r.reset();return *r;}"),
        ("swap present", "", "int f(int& n){R r(n);R s;if(!r)return 0;r.swap(s);return *s;}"),
        ("swap empty read", "CX2005", "int f(int& n){R r(n);R s;if(!r)return 0;r.swap(s);return *r;}"),
        ("both branches", "", "R f(int& n,bool b){int x=1;R r(x);if(b)r.emplace(n);else r.reset();return r;}"),
        ("one branch", "CX2004", "R f(int& n,bool b){int x=1;R r(n);if(b)r.emplace(x);return r;}"),
        ("temporary slot", "", "int& f(int& n){return R{}.emplace(n);}")]:
    optional_ref_case(name,code,body)

# Cpp2 UFCS emits ordinary standard forwarding functions and empty generic
# lambdas. Compose only already checked, unconditional single-write summaries;
# preserve conservative handling of side effects and ambiguous receivers.
for name, code, body in [
        ('forwarding std forward receiver', '',
         'void put(R& d,int& s){std::forward<R&>(d).emplace(s);}'),
        ('forwarding std move receiver', '',
         'void put(R& d,int& s){std::move(d).emplace(s);}'),
        ('forwarding std forward local', 'CX2004',
         'void put(R& d){int x=1;std::forward<R&>(d).emplace(x);}'),
        ('forwarding generic body', '',
         'template<class T>void put(T&& d,int& s){std::forward<T>(d).emplace(s);}void use(R&d,int&s){put(d,s);}'),
        ('forwarding return helper caller', '',
         'int& inner(R& d,int& s){return d.emplace(s);} void put(R& d,int& s){inner(d,s);}R f(int& n){int x=1;R r(x);put(r,n);return r;}'),
        ('forwarding return helper local', 'CX2004',
         'int& inner(R& d,int& s){return d.emplace(s);} void put(R& d,int& s){inner(d,s);}R f(int& n){int x=1;R r(n);put(r,x);return r;}'),
        ('forwarding lambda caller', '',
         'void put(R&d,int&s){[]<class T,class U>(T&& a,U&& b)->decltype(auto){return std::forward<T>(a).emplace(std::forward<U>(b));}(d,s);}R f(int&n){int x=1;R r(x);put(r,n);return r;}'),
        ('forwarding lambda local', 'CX2004',
         'void put(R&d,int&s){[]<class T,class U>(T&& a,U&& b)->decltype(auto){return std::forward<T>(a).emplace(std::forward<U>(b));}(d,s);}R f(int&n){int x=1;R r(n);put(r,x);return r;}'),
        ('forwarding constexpr lambda caller', '',
         'void put(R&d,int&s){[]<class T,class U>(T&& a,U&& b) noexcept ->decltype(auto){if constexpr(requires{std::forward<T>(a).emplace(std::forward<U>(b));})return std::forward<T>(a).emplace(std::forward<U>(b));else return a;}(d,s);}R f(int&n){int x=1;R r(x);put(r,n);return r;}'),
        ('forwarding constexpr lambda local', 'CX2004',
         'void put(R&d,int&s){[]<class T,class U>(T&& a,U&& b) noexcept ->decltype(auto){if constexpr(requires{std::forward<T>(a).emplace(std::forward<U>(b));})return std::forward<T>(a).emplace(std::forward<U>(b));else return a;}(d,s);}R f(int&n){int x=1;R r(n);put(r,x);return r;}'),
        ('forwarding conditional receiver', 'CX2011',
         'void put(R&a,R&b,int&s,bool c){std::forward<R&>(c?a:b).emplace(s);}'),
        ('forwarding user std overload', 'CX2011',
         'namespace std{R& forward(R& d){return d;}}void put(R&d,int&s){std::forward(d).emplace(s);}'),
        ('forwarding runtime branch', 'CX2004',
         'void put(R&d,int&s,bool b){if(b)d.emplace(s);}R f(int&n,bool b){int x=1;R r(x);put(r,n,b);return r;}'),
        ('forwarding conditional double write', 'CX2004',
         'void put(R&d,int&s,int&t,bool b){d.emplace(s);if(b)d.emplace(t);}R f(int&n,bool b){int x=1;R r(n);put(r,n,x,b);return r;}'),
        ('forwarding captured closure', 'CX2004',
         'void put(R&d,int&s){int z=0;[z](R&a,int&b)->int&{return a.emplace(b);}(d,s);}R f(int&n){int x=1;R r(x);put(r,n);return r;}'),
        ('forwarding effectful closure factory', 'CX2004',
         'using E=decltype([]{});E make(R&d){d.reset();return{};}int& inner(E,R&d,int&s){return d.emplace(s);}void put(R&d,int&s){inner(make(d),d,s);}R f(int&n){int x=1;R r(x);put(r,n);return r;}'),
        ('forwarding sequential reset', 'CX2005',
         'void put(R&d,int&s){[]<class T,class U>(T&& a,U&& b)->decltype(auto){return std::forward<T>(a).emplace(std::forward<U>(b));}(d,s);d.reset();}int f(int&n){R r(n);put(r,n);return *r;}'),
        ('forwarding return before replacement', 'CX2004',
         'int& put(R&d,int&s){return d.emplace(s);}R f(int&n){int x=1;R r(x);R old=r;put(r,n);return old;}'),
]:
    optional_ref_case(name,code,body)

# Typed summaries only replace the old set for a single proven write.
for name, code, setter, call, result in [
        ("set local", "CX2004", "void put(R& d,int& s){d.emplace(s);}", "R r(n);put(r,x);", "r"),
        ("set caller", "", "void put(R& d,int& s){d.emplace(s);}", "R r(x);put(r,n);", "r"),
        ("set alias", "CX2004", "void put(R& d,int& s){d.emplace(s);}", "R r(n);R& a=r;put(a,x);", "r"),
        ("set alias caller", "", "void put(R& d,int& s){d.emplace(s);}", "R r(x);R& a=r;put(a,n);", "r"),
        ("before overwrite", "CX2004", "void put(R& d,int& s){d.emplace(s);}", "R r(x);R old=r;put(r,n);", "old"),
        ("after overwrite", "", "void put(R& d,int& s){d.emplace(s);}", "R r(n);R old=r;put(r,x);", "old"),
        ("reverse local", "CX2004", "void put(int& s,R& d){d.emplace(s);}", "R r(n);put(x,r);", "r"),
        ("reverse caller", "", "void put(int& s,R& d){d.emplace(s);}", "R r(x);put(n,r);", "r"),
        ("set field", "CX2004", "void put(R& d,int& s){d.emplace(s);}", "struct H{R a;};H h{n};put(h.a,x);", "h.a"),
        ("set sibling", "CX2004", "void put(R& d,int& s){d.emplace(s);}", "struct H{R a,b;};H h{n,x};put(h.a,n);", "h.b"),
        ("set reset", "", "void put(R& d){d.reset();}", "R r(x);put(r);", "r"),
        ("set nullopt", "", "void put(R& d){d=std::nullopt;}", "R r(x);put(r);", "r"),
        ("assign local", "CX2004", "void put(R& d,int& s){d=s;}", "R r(n);put(r,x);", "r"),
        ("assign caller", "", "void put(R& d,int& s){d=s;}", "R r(x);put(r,n);", "r"),
        ("copy local", "CX2004", "void put(R& d,const R& s){d=s;}", "R r(n),q(x);put(r,q);", "r"),
        ("copy caller", "", "void put(R& d,const R& s){d=s;}", "R r(x),q(n);put(r,q);", "r"),
        ("conditional old", "CX2004", "void put(R& d,int& s,bool b){if(b)d.emplace(s);}", "R r(x);put(r,n,b);", "r"),
        ("conditional new", "CX2004", "void put(R& d,int& s,bool b){if(b)d.emplace(s);}", "R r(n);put(r,x,b);", "r"),
        ("conditional caller", "", "void put(R& d,int& s,bool b){if(b)d.emplace(s);}", "R r(n);put(r,m,b);", "r"),
        ("conditional conflict", "CX2008", "void put(R& d,int& s,bool b){if(b)d.emplace(s);}", "R r(n);put(r,n,b);", "r"),
        ("unknown old", "CX2004", "void put(R&,int&);", "R r(x);put(r,n);", "r"),
        ("unknown new", "CX2004", "void put(R&,int&);", "R r(n);put(r,x);", "r"),
        ("unknown caller", "", "void put(R&,int&);", "R r(n);put(r,m);", "r"),
        ("unknown conflict", "CX2008", "void put(R&,int&);", "R r(n);put(r,n);", "r"),
        ("unknown scalar", "", "void put(R&,int);", "R r(n);put(r,x);", "r"),
        ("unknown replaced", "", "void put(R&,int&);", "R r(n);put(r,x);r.emplace(n);", "r"),
        ("unknown conditional alias", "CX2011", "void put(R&,int&);", "R r(n),s(n);put(b?r:s,x);", "r"),
        ("multi write", "CX2004", "void put(R& d,int& s,int& t){d.emplace(t);d.emplace(s);}", "R r(n);put(r,x,n);", "r"),
        ("member", "CX2004", "struct H{void put(R& d,int& s){d.emplace(s);}};", "R r(n);H h;h.put(r,x);", "r"),
        ("member caller", "", "struct H{void put(R& d,int& s){d.emplace(s);}};", "R r(x);H h;h.put(r,n);", "r"),
        ("forward escaped", "CX2004", "void put(R& d,int& s){d.emplace(s);}", "R r(n);{int z=1;put(r,z);}", "r")]:
    optional_ref_case("call "+name,code,setter+"R f(int& n,int& m,bool b){int x=1;"+call+"return "+result+";}")

for name, code, body in [
        ("external output", "CX2004", "void put(R& d,int& s){d.emplace(s);}void f(R& r){int x=1;put(r,x);}"),
        ("empty checked", "CX2005", "void put(R& d){d.reset();}int f(R& r){if(r){put(r);return *r;}return 0;}"),
        ("engaged", "", "void put(R& d,int& s){d.emplace(s);}int f(int& n){R r;put(r,n);return *r;}"),
        ("temporary argument", "CX2004", "using C=std::optional<const int&>;void put(C& d,const int& s){"
                                        "d.emplace(s);}C f(){C r;put(r,1);return r;}"),
        ("conditional member", "CX2011", "R f(int& n,bool b){int x=1;R r(n),s(n);(b?r:s).emplace(x);return r;}"),
        ("conditional assignment", "CX2004", "R f(int& n,bool b){int x=1;R r(n),s(n);(b?r:s)=x;return r;}"),
        ("conditional swap", "CX2011", "R f(int& n,bool b){int x=1;R r(n),s(n),t(x);std::swap(b?r:s,t);return r;}"),
        ("conditional exchange", "CX2011", "R f(int& n,bool b){int x=1;R r(n),s(n);std::exchange(b?r:s,x);return r;}"),
        ("nullopt with effect", "CX2004", "std::nullopt_t set(R& r,int& x){r.emplace(x);return std::nullopt;}"
                                        "void put(R& dst,R& other,int& x){dst=set(other,x);}"
                                        "R f(int& n){int x=1;R dst(n),other;put(dst,other,x);return other;}"),
        ("sibling null", "CX2004", "R f(int& n){struct H{R a,b;};int x=1;H h{n,x};h.a=std::nullopt;return h.b;}")]:
    optional_ref_case("call "+name,code,body)

# Unknown rebinding includes the possible empty state, even with no new
# candidate source. A new guard or a known replacement can establish presence.
for name, code, helper, body in [
        ("external", "CX2005", "void put(R&);", "R r(n);put(r);return *r;"),
        ("conditional", "CX2005", "void put(R& r,bool b){if(b)r.reset();}", "R r(n);put(r,b);return *r;"),
        ("prechecked", "CX2005", "void put(R&);", "R r(n);if(r){put(r);return *r;}return 0;"),
        ("alias", "CX2005", "void put(R&);", "R r(n);R& a=r;if(r){put(a);return *r;}return 0;"),
        ("field", "CX2005", "void put(R&);", "struct H{R a;};H h{n};if(h.a){put(h.a);return *h.a;}return 0;"),
        ("parameter", "CX2005", "void put(R&);", "if(p){put(p);return *p;}return 0;"),
        ("caught", "CX2005", "void put(R&);", "R r(n);try{put(r);}catch(...){return *r;}return 0;"),
        ("rechecked", "", "void put(R&);", "R r(n);put(r);if(r)return *r;return 0;"),
        ("replaced", "", "void put(R&);", "R r(n);put(r);r.emplace(n);return *r;"),
        ("observer", "", "void put(R& r){(void)r.has_value();}", "R r(n);put(r);return *r;")]:
    optional_ref_case("presence "+name,code,helper+"int run(R& p,int& n,bool b){"+body+"}")

# Field updates keep the other origins of the enclosing aggregate.
for name, code, body in [
        ("field member swap", "CX2004", "H h{n};R r(x);h.a.swap(r);return h.a;"),
        ("field free swap", "CX2004", "H h{n};R r(x);std::swap(h.a,r);return h.a;"),
        ("field reverse swap", "CX2004", "H h{n};R r(x);std::swap(r,h.a);return h.a;"),
        ("field source", "CX2004", "H h{x};R r(n);std::swap(h.a,r);return r;"),
        ("field caller", "", "H h{n};R r(n);h.a.swap(r);return h.a;"),
        ("field between", "CX2004", "H h{n},v{x};h.a.swap(v.a);return h.a;"),
        ("field exchange", "CX2004", "H h{n};std::exchange(h.a,x);return h.a;"),
        ("field exchange caller", "", "H h{n};std::exchange(h.a,n);return h.a;"),
        ("field snapshot local", "CX2004", "H h{x};return std::exchange(h.a,n);"),
        ("field snapshot caller", "", "H h{n};return std::exchange(h.a,x);")]:
    optional_ref_case(name,code,"R f(int& n){struct H{R a;};int x=1;"+body+"}")

for name, code, body in [
        ("field sibling swap", "CX2004", "R f(int& n){struct H{R a,b;};int x=1;H h{n,x};"
                                        "R r(n);std::swap(h.a,r);return h.b;}"),
        ("field pair empty", "CX2005", "int f(int& n){struct H{R a,b;};H h{n,std::nullopt};"
                                       "if(h.a){std::swap(h.a,h.b);return *h.a;}return 0;}"),
        ("field exchange empty", "CX2005", "int f(int& n){struct H{R a;};H h{n};if(h.a){"
                                           "std::exchange(h.a,std::nullopt);return *h.a;}return 0;}"),
        ("copy present", "", "int f(int& n){R r;r.emplace(n);R q=r;return *q;}"),
        ("copy absent", "CX2005", "int f(int& n){R r(n);R old;old.reset();r=old;return *r;}"),
        ("assigned present", "", "int f(int& n){R r;r=n;return *r;}"),
        ("assigned alias", "", "int f(int& n){R r;R& a=r;a=n;return *r;}"),
        ("assigned copy", "", "int f(int& n){R r;R q;q.emplace(n);r=q;return *r;}"),
        ("exchanged present", "", "int f(int& n){R r(n);if(r){auto old=std::exchange(r,std::nullopt);"
                                   "return *old;}return 2;}"),
        ("exchanged empty", "CX2005", "int f(int& n){R r;r.reset();auto old=std::exchange(r,n);return *old;}"),
        ("exchange copy", "", "int f(int& n){R r;r.emplace(n);R q;std::exchange(q,r);return *q;}"),
        ("exception local", "CX2004", "void f(int& n){int x=1;R r(n);r.emplace(x);throw r;}"),
        ("exception repaired", "", "void f(int& n){int x=1;R r(x);r.emplace(n);throw r;}"),
        ("throwing conversion", "CX2004", "R f(int& n){struct C{int& a;operator int&()const{throw 1;}};"
                                          "int x=1;R r(x);try{r.emplace(C{n});}catch(...){return r;}return r;}"),
        ("custom ranges", "CX2011", "struct T{};void swap(std::optional<T&>&,std::optional<T&>&){}"
                                    "void f(T& x){std::optional<T&> a(x),b;std::ranges::swap(a,b);}")]:
    optional_ref_case(name,code,body)

for name, code, body in [
        ("local pointer", "CX2004", "int* f(int& n){int x=1;R r(n);r.emplace(x);return r.get_ptr();}"),
        ("caller pointer", "", "int* f(int& n){int x=1;R r(x);r.emplace(n);return r.get_ptr();}"),
        ("preserved pointer", "", "int* f(int& n){int x=1;R r(n);auto p=r.get_ptr();r.emplace(x);return p;}"),
        ("pointer alias", "CX2004", "int* f(int& n){int x=1;R r(n);R& a=r;a.emplace(x);return a.get_ptr();}")]:
    optional_ref_case("C++29 "+name,code,body)

for name, code, body in [
        ("local lookup", "CX2004", "R f(){M m{{1,2}};return m.lookup(1);}"),
        ("caller lookup", "", "R f(M& m){int key=1;return m.lookup(key);}"),
        ("clear", "CX2003", "int f(M& m){auto r=m.lookup(1);if(!r)return 0;m.clear();return *r;}"),
        ("read before clear", "", "int f(M& m){auto r=m.lookup(1);if(!r)return 0;int n=*r;m.clear();return n;}"),
        ("retarget", "", "R f(M& m,int& n){auto r=m.lookup(1);r.emplace(n);m.clear();return r;}"),
        ("copy still bound", "CX2003", "int f(M& m,int& n){auto r=m.lookup(1);R s=r;r.emplace(n);"
                                      "m.clear();if(!s)return 0;return *s;}")]:
    optional_ref_case("C++29 "+name,code,"using M=std::map<int,int>;"+body,"#include <map>\n")

# Cross-thread borrows are classified on the decayed task payload. A
# lexical concurrency grant cannot also authorize a pointer dereference.
thread_header = "#include <thread>\n#include <functional>\n"
def thread_example(name, code, source, extra="", *flags):
    example("thread payload "+name, code, thread_header+extra+source, *flags)

thread_example("temporary address","CX1015",
               "void work(int*){} void f(){int x=2;std::thread t(work,&x);t.join();}")
thread_example("addressof","CX1015",
               "void f(){int x=2;std::jthread t([](int*){},std::addressof(x));}","#include <memory>\n")
thread_example("local array","CX1015","void f(){int a[2]{};std::thread t([](int*){},a);t.join();}")
thread_example("array reference","CX1015",
               "void f(int (&a)[2]){std::thread t([](int*){},a);t.join();}")
thread_example("pointer result","CX1015",
               "int* address(int&);void f(){int n=0;std::thread t([](int*){},address(n));t.join();}")
thread_example("null literal","","void f(){std::thread t([](int*){},nullptr);t.join();}")
thread_example("typed null","","void f(){std::thread t([](int*){},static_cast<int*>(nullptr));t.join();}")
thread_example("string literal","","void f(){std::thread t([](const char*){},\"abc\");t.join();}")
thread_example("function pointer","","void work(){} void f(){auto cb=&work;std::thread t(cb);t.join();}")
thread_example("scalar reference copy","",
               "void f(){int x=2;int& a=x;std::thread t([](int){},a);t.join();}")
thread_example("container reference copy","",
               "void f(const std::vector<int>& v){std::thread t([](std::vector<int>){},v);t.join();}",
               "#include <vector>\n")
thread_example("borrow carried by reference","CX1015",
               "void f(std::string_view& v){std::thread t([](std::string_view){},v);t.join();}",
               "#include <string_view>\n")
thread_example("init list","CX1015",
               "void f(){auto a={1,2};std::thread t([a]{(void)a;});t.join();}")
thread_example("recursive owner","","struct N{std::vector<N> a;};"
               "void f(){N n;std::thread t([n]{(void)n;});t.join();}","#include <vector>\n")
thread_example("recursive borrowed","CX1015",
               "struct N{std::vector<N> a;std::string_view b;};"
               "void f(N n){std::thread t([n]{(void)n;});t.join();}","#include <vector>\n#include <string_view>\n")
thread_example("async pointer","CX1015",
               "void f(){int n=0;auto t=std::async(std::launch::async,[](int*){},&n);t.get();}",
               "#include <future>\n")
thread_example("thread move","","void f(){std::thread t([]{});std::thread u(std::move(t));u.join();}")
thread_example("address grant","","void f(){int n=0;"
               '[[cx::unsafe("concurrency")]]{std::thread t([](int*){},&n);t.join();}}',"",
               "-fcx-unsafe-categories")
thread_example("different grant","CX1015","void f(){int n=0;"
               '[[cx::unsafe("pointer_deref")]]{std::thread t([](int*){},&n);t.join();}}')
thread_example("grant still checks dereference","CX1003",
               'int f(int* p){[[cx::unsafe("concurrency")]]{return *p;}}')

# Container arguments can carry loans through their elements and policy objects.
for name, header, kind, borrowed in [
        ("view elements","vector","std::vector<View>",True),
        ("owned elements","vector","std::vector<std::string>",False),
        ("pointers","vector","std::vector<int*>",True),
        ("owned records","vector","std::vector<Owner>",False),
        ("borrowed records","vector","std::vector<Item>",True),
        ("reference wrappers","list","std::list<std::reference_wrapper<int>>",True),
        ("nested views","deque","std::deque<std::pair<int, View>>",True),
        ("mapped view","map","std::map<int,View>",True),
        ("view keys","unordered_map","std::unordered_map<View,int>",True),
        ("owned map","map","std::map<int,std::string>",False),
        ("pointer set","set","std::set<const int*>",True),
        ("owned pointer","memory","std::unique_ptr<int>",False),
        ("borrowed pointee","memory","std::unique_ptr<View>",True),
        ("shared view","memory","std::shared_ptr<View>",True),
        ("shared const","memory","std::shared_ptr<const int>",False),
        ("expected view","expected","std::expected<int,View>",True),
        ("expected owner","expected","std::expected<int,std::string>",False)]:
    thread_example(name,"CX1015" if borrowed else "",
                   "using View=std::string_view;struct Item{View data;};struct Owner{int data;};"
                   "void f("+kind+" item){std::thread t([item=std::move(item)]{(void)item;});t.join();}",
                   "#include <"+header+">\n#include <string>\n#include <string_view>\n")
thread_example("borrowed element value","CX1015",
               'void f(){std::string s="abc";std::vector<std::string_view> v{s};'
               'std::thread t([](auto){},std::move(v));t.join();}',"#include <vector>\n#include <string>\n")
thread_example("erased view element","CX1015",
               'void f(){std::string s="a";std::vector<std::string_view> v{s};'
               'std::function<void()> a=[v]{(void)v;};std::thread t(a);t.join();}',
               "#include <vector>\n#include <string>\n")

thread_example("extra deleter reference","CX1015",
               "struct Del{void operator()(int*)const{}};void f(std::unique_ptr<int,Del&> p){"
               "std::thread t([p=std::move(p)]{(void)p;});t.join();}","#include <memory>\n")
thread_example("extra deleter owned","",
               "struct Del{void operator()(int*)const{}};void f(std::unique_ptr<int,Del> p){"
               "std::thread t([p=std::move(p)]{(void)p;});t.join();}","#include <memory>\n")
thread_example("extra comparator","CX1015",
               "struct By{bool& rev;bool operator()(int x,int y)const{return rev?x>y:x<y;}};"
               "void f(std::map<int,int,By> m){std::thread t([m]{(void)m;});t.join();}","#include <map>\n")
thread_example("extra view owner","CX1015",
               "void f(std::vector<std::string_view> v){auto a=std::views::all(std::move(v));"
               "std::thread t([a=std::move(a)]{(void)a;});t.join();}",
               "#include <ranges>\n#include <vector>\n#include <string_view>\n")
thread_example("extra owner of values","",
               "void f(std::vector<int> v){auto a=std::views::all(std::move(v));"
               "std::thread t([a=std::move(a)]{(void)a;});t.join();}",
               "#include <ranges>\n#include <vector>\n")
thread_example("extra single view","CX1015",
               "void f(std::string_view v){auto a=std::views::single(v);"
               "std::thread t([a]{(void)a;});t.join();}","#include <ranges>\n#include <string_view>\n")
thread_example("extra erased functor","CX1015",
               "struct Task{std::vector<std::string_view> values;void operator()()const{}};"
               "void f(Task task){std::function<void()> a=task;std::thread t(a);t.join();}",
               "#include <vector>\n#include <string_view>\n")
thread_example("extra owned functor","",
               "struct Task{std::vector<int> values;void operator()()const{}};"
               "void f(Task task){std::function<void()> a=task;std::thread t(a);t.join();}",
               "#include <vector>\n")
thread_example("extra C++26 function reference","CX1015",
               "void f(){int n=0;auto cb=[&]{++n;};std::function_ref<void()> a=cb;"
               "std::thread t(a);t.join();}")
thread_example("extra C++26 copyable function","CX1015",
               "void f(){int n=0;std::copyable_function<void()> a=[&]{++n;};"
               "std::thread t([a]()mutable{a();});t.join();}")

# A captured std::function may itself contain a borrowed closure.
erased_task = "using F=std::function<void()>;void f(bool pick){int n=1;F a=[&]{++n;};"
for name, body, borrowed in [
        ("temporary","std::thread t([a]{a();});",True),
        ("saved","auto c=[a]{a();};std::thread t(c);",True),
        ("saved cleared","auto c=[a]{a();};a=[]{};std::thread t(c);",True),
        ("saved late borrow","a=[]{};auto c=[a]{a();};a=[&]{++n;};std::thread t(c);",False),
        ("copied","auto c=[a]{a();};auto d=c;a=[]{};std::thread t(d);",True),
        ("nested","auto c=[a]{a();};std::thread t([c]{c();});",True),
        ("moved","auto c=[b=std::move(a)]{b();};std::thread t(std::move(c));",True),
        ("multi","F b=[]{};std::thread t([b,a]{b();a();});",True),
        ("multi saved","F b=[]{};auto c=[a,b]{a();b();};std::thread t(c);",True),
        ("branch","if(pick)a=[]{};std::thread t([a]{a();});",True),
        ("overwritten","a=[]{};std::thread t([a]{a();});",False),
        ("owned","F b=[n]{(void)n;};auto c=[b]{b();};std::thread t(c);",False),
        ("owned nested","a=[]{};auto c=[a]{a();};std::thread t([c]{c();});",False),
        ("owned overwritten","if(pick)a=[]{};else a=[n]{(void)n;};std::thread t([a]{a();});",False)]:
    thread_example("erased "+name,"CX1015" if borrowed else "",erased_task+body+"t.join();}")
thread_example("erased async","CX1015",erased_task+"auto t=std::async([a]{a();});t.get();}",
               "#include <future>\n")
thread_example("erased grant","",erased_task+
               'auto c=[a]{a();};[[cx::unsafe("concurrency")]]{std::thread t(c);t.join();}}',"",
               "-fcx-unsafe-categories")
thread_example("erased callable jthread","CX1015",erased_task+"std::jthread t([a]{a();});}")
thread_example("erased move only","CX1015",
               "void f(){int n=0;std::move_only_function<void()> a=[&]{++n;};"
               "std::thread t([b=std::move(a)]()mutable{b();});t.join();}")

for name, body, borrowed in [
        ("inline","return [a]{a();};",True),
        ("saved","auto c=[a]{a();};return c;",True),
        ("reassigned","auto c=[a]{a();};a=[]{};return c;",True),
        ("reboxed","F c=[a]{a();};return c;",True),
        ("reset","a=[]{};return [a]{a();};",False),
        ("owned","F b=[n]{(void)n;};return [b]{b();};",False),
        ("local use","auto c=[a]{a();};c();return n;",False)]:
    thread_example("escape "+name,"CX2006" if borrowed else "",
                   "using F=std::function<void()>;auto f(){int n=0;F a=[&]{++n;};"+body+"}")
thread_example("escape outer","CX2006","using F=std::function<void()>;"
               "void f(){F b;{int n=0;F a=[&]{++n;};b=[a]{a();};}b();}")

# A branch creating a closure can be shorter than the declarations it captures.
callback_entry = "using F=std::function<void()>;void f(bool pick,int n){F a=[]{};"
thread_example("scope local","",callback_entry+
               "int x=0;if(pick)a=[&]{++x;};a();}")
thread_example("scope parameter","",callback_entry+
               "if(pick)a=[&]{++n;};a();}")
thread_example("scope both outer","",callback_entry+
               "int x=0;if(pick)a=[&]{++x;++n;};a();}")
thread_example("scope one inner","CX2006",callback_entry+
               "if(pick){int x=0;a=[&]{++n;++x;};}a();}")
thread_example("scope branch send","CX1015",callback_entry+
               "if(pick)a=[&]{++n;};std::thread t([a]{a();});t.join();}")
thread_example("scope reset and send","",callback_entry+
               "if(pick)a=[&]{++n;};a=[]{};std::thread t([a]{a();});t.join();}")

# Portable mode cannot rely on traps inserted by the hosted engine.
# Static facts must dominate the operation on every reachable path.
def bounded(name, code, body):
    example("bounded " + name, code, body, "--portable")

bounded("unsigned array", "", "int f(unsigned i){int a[10]={};if(i<10)return a[i];return 0;}")
bounded("unsigned wrong array", "CX3003", "int f(unsigned i){int a[10]={};if(i<=10)return a[i];return 0;}")
bounded("missing lower", "CX3003", "int f(int i){int a[10]={};if(i<10)return a[i];return 0;}")
bounded("signed and", "", "int f(int i){int a[10]={};if(i>=0 && i<10)return a[i];return 0;}")
bounded("signed or early", "", "int f(int i){int a[10]={};if(i<0 || i>=10)return 0;return a[i];}")
bounded("negation", "", "int f(int i){int a[10]={};if(!(i>=0 && i<10))return 0;return a[i];}")
bounded("assignment", "", "int f(int i){int a[10]={};i=2;return a[i];}")
bounded("join", "", "int f(bool flag){int a[10]={};int i;if(flag)i=3;else i=8;return a[i];}")
bounded("join escaped", "CX3003", "int f(bool b,int i){int a[10]={};if(b)i=2;return a[i];}")
bounded("both edges reused", "CX3003", "int f(unsigned i){int a[10]={};if(i<10) a[i]=1;return a[i];}")
bounded("write index", "", "void f(unsigned i,int(&a)[10]){if(i<10)a[i]=4;}")
bounded("changed after check", "CX3003", "int f(unsigned i){int a[10]={};if(i>=10)return 0;++i;return a[i];}")
bounded("stale call", "CX3003", "void alter(unsigned&);int f(unsigned i){int a[10]={};if(i>=10)return 0;alter(i);return a[i];}")
bounded("stale through alias", "CX3003", "int f(unsigned i){int a[10]={};if(i>=10)return 0;auto& r=i;r=10;return a[i];}")
bounded("volatile", "CX3003", "int f(){volatile unsigned i=2;int a[10]={};if(i<10)return a[i];return 0;}")
bounded("arithmetic index", "", "int f(int i){int a[200]={};if(i<0||i>=100)return 0;return a[2*i+1];}")
bounded("arithmetic edge", "CX3003", "int f(int i){int a[199]={};if(i<0||i>=100)return 0;return a[2*i+1];}")
bounded("unsigned wrap", "CX3003", "int f(unsigned i){int a[5]={};if(i<5)return a[i-1];return 0;}")
bounded("narrow guard", "CX3003", "int f(unsigned i){int a[5]={};if(static_cast<unsigned char>(i)<5)return a[i];return 0;}")
bounded("guard zero unsigned", "", "unsigned f(unsigned x,unsigned y){if(y==0)return 0;return x/y;}")
bounded("guard zero signed", "CX3005", "int f(int x,int y){if(y==0)return 0;return x/y;}")
bounded("guard minus one", "", "int f(int x,int y){if(y!=0 && y!=-1)return x%y;return 0;}")
bounded("guard dividend", "", "int f(int x,int y){if(x>=0 && y!=0)return x/y;return 0;}")
bounded("guard positive divisor", "", "int f(int x,int y){if(1<=y)return x/y;return 0;}")
bounded("denominator changed", "CX3005", "int f(int x,int y){if(y<=0)return 0;y=0;return x/y;}")
bounded("shift", "", "unsigned f(unsigned x,int n){if(n>=0&&n<32)return x<<n;return 0;}")
bounded("bad shift", "CX3007", "unsigned f(unsigned x,int n){if(n<32)return x>>n;return 0;}")
bounded("negative shift", "CX3007", "int f(int x,int n){if(n<0)return x<<n;return 0;}")
bounded("add", "", "int f(int x){if(x<__INT_MAX__)return x+1;return x;}")
bounded("negate", "", "int f(int x){if(x>=-__INT_MAX__)return -x;return x;}")
bounded("negative minimum", "CX3008", "int f(int x){if(x<=0)return -x;return x;}")
bounded("multiply", "", "int f(int x){if(-1000<=x&&x<=1000)return x*x;return 0;}")
bounded("multiply too far", "CX3008", "int f(int x){if(-100000<=x&&x<=100000)return x*x;return 0;}")
bounded("both operand bounds", "", "int f(int x,int y){if(x<0||y<0||x>4||y>3)return 0;return x+y*2;}")
bounded("unbounded right", "CX3008", "int f(int x,int y){if(x>=0&&x<10)return y+x;return 0;}")
bounded("disjoint path", "CX3008", "int f(bool b,int x){if(b&&x<10)return 2;return x+1;}")
bounded("loop", "", "void f(int(&a)[10]){for(int i=0;i<10;++i)a[i]=i;}")
bounded("loop off by one", "CX3003", "void f(int(&a)[10]){for(int i=0;i<=10;++i)a[i]=i;}")
bounded("loop increment overflow", "CX3008", "void f(int i,int n){for(;i<=n;++i){}}")
bounded("modify", "", "int f(int x){if(x>=0&&x<100){x+=10;return x*5;}return 0;}")
bounded("macro", "", "#define GET(a,i) a[i]\nint f(unsigned i){int a[4]={};if(i<4)return GET(a,i);return 0;}")
bounded("template", "", "template<unsigned N>int g(unsigned i){int a[N]={};if(i<N)return a[i];return 0;}int f(unsigned n){return g<8>(n);}")
bounded("template bad", "CX3003", "template<unsigned N>int g(unsigned i){int a[N]={};if(i<=N)return a[i];return 0;}int f(unsigned n){return g<8>(n);}")
bounded("indirect return", "", "int f(short x,short y){return x-y;}")
bounded("residual operations", "CX3008", "int f(int x){if(x<0||x>100)return 0;return x*100+__INT_MAX__;}")

# A proof about a container stays valid only while its size is stable.
# Matching the receiver and the index matters for branch joins.
arrays = "#include <array>\n#include <span>\nusing A=std::array<int,5>;using S=std::span<int,5>;"
vectors = "#include <vector>\nusing V=std::vector<int>;"
example("extent constant array", "CX3001", arrays + "int f(A& a){return a[5];}")
example("extent fixed span", "CX3001", arrays + "int f(S a){return a[7];}")
example("extent empty front", "CX3001",arrays + "int f(){std::array<int,0> a{};return a.front();}")
example("extent constant unsafe", "CX3001", arrays + "int f(A& a){[[cx::unsafe]]{return a[5];}}")
bounded("extent constant ok", "", arrays + "int f(A& a){return a[4];}")
bounded("extent static span", "", arrays + "int f(S a,unsigned i){if(i<5)return a[i];return 0;}")
bounded("extent fixed loop", "", arrays + "void f(A& a){for(unsigned i=0;i<5;++i)a[i]=1;}")
bounded("extent static wrong", "CX3003", arrays + "int f(A& a,unsigned i){if(i<6)return a[i];return 0;}")
bounded("extent dynamic span", "", arrays + "int f(std::span<int> v,unsigned i){if(i<v.size())return v[i];return 0;}")
bounded("extent dynamic unknown", "CX3003", arrays + "int f(std::span<int> v,unsigned i){if(i<5)return v[i];return 0;}")
bounded("extent size", "", vectors + "int f(V& v,unsigned i){if(i<v.size())return v[i];return 0;}")
bounded("extent size inverse", "", vectors + "int f(const V& v,unsigned i){if(v.size()<=i)return 0;return v[i];}")
bounded("extent size equal edge", "CX3003", vectors + "int f(V& v,unsigned i){if(i<=v.size())return v[i];return 0;}")
bounded("extent constant witness", "", vectors + "int f(V& v){if(v.size()>2)return v[2];return 0;}")
bounded("extent front proof", "", vectors + "int f(V& v){if(v.empty())return 0;return v.front();}")
bounded("extent back proof", "", vectors + "int f(V& v){if(!v.empty())return v.back();return 0;}")
bounded("extent unguarded front", "CX3003", vectors + "int f(V& v){return v.front();}")
bounded("extent pop once", "", vectors + "void f(V& v){if(!v.empty())v.pop_back();}")
bounded("extent pop twice", "CX3003", vectors + "void f(V& v){if(!v.empty()){v.pop_back();v.pop_back();}}")
bounded("extent mixed", "", vectors +
        "int f(V& a,unsigned i){if(i<100 && a.size()>=200)return a[2*i+1];return 0;}")
bounded("extent mixed span", "", arrays +
        "int f(std::span<int> a,unsigned i){if(i<100&&a.size()>=200)return a[2*i+1];return 0;}")
bounded("extent mixed span mismatch", "CX3003", arrays +
        "int f(std::span<int> a,unsigned i){if(i<100&&a.size()>=199)return a[2*i+1];return 0;}")
bounded("extent different receiver", "CX3003", vectors +
        "int f(V& a,V& b,unsigned i){if(i<a.size())return b[i];return 0;}")
bounded("extent receiver member mismatch", "CX3003", vectors +
        "struct W{V a,b;};int f(W& w,unsigned i){if(i<w.a.size())return w.b[i];return 0;}")
bounded("extent different index", "CX3003", vectors +
        "int f(V& a,unsigned i,unsigned j){if(i<a.size())return a[j];return 0;}")
bounded("extent stale increment", "CX3003", vectors +
        "int f(V& a,unsigned i){if(i>=a.size())return 0;++i;return a[i];}")
bounded("extent stale change", "CX3003", vectors +
        "int f(V& a,unsigned i){if(i>=a.size())return 0;a.clear();return a[i];}")
bounded("extent stale call", "CX3003", vectors +
        "void touch(V&);int f(V& a,unsigned i){if(i>=a.size())return 0;touch(a);return a[i];}")
bounded("extent stale alias", "CX3003", vectors +
        "int f(V& a,unsigned i){auto& r=a;if(i>=a.size())return 0;r.clear();return a[i];}")
bounded("extent stale effect", "CX3003", vectors +
        "void unknown();int f(V& a,unsigned i){if(i>=a.size())return 0;unknown();return a[i];}")
bounded("extent stale return helper", "CX3003", vectors +
        "V& mix(V& v);int f(V& a,unsigned i){if(i>=a.size())return 0;return mix(a)[i];}")
bounded("extent stale branch", "CX3003", vectors +
        "int f(V& a,unsigned i,bool b){if(i>=a.size())return 0;if(b)a.clear();return a[i];}")
bounded("extent common lower bound", "",vectors +
        "int f(V& a,bool b){if(b){if(a.size()<2)return 0;}else if(a.size()<4)return 0;return a[1];}")
bounded("extent stale short circuit", "CX3003", vectors +
        "int f(V& a,unsigned i,bool b){if(i<a.size()||b)return a[i];return 0;}")
bounded("extent indexed loop", "", vectors +
        "void f(V& a){for(unsigned i=0;i<a.size();++i)a[i]=1;}")
bounded("extent escape hatch", "", vectors +
        'int f(V& a,unsigned i){[[cx::unsafe("unchecked_index")]]{return a[i];}}')

example("slots uninitialized std array","CX2007",arrays+"int f(){A a;return a[2];}")
example("slots initialized std array","",arrays+"int f(){A a{};return a[2];}")
example("slots partial success","",arrays+"int f(){A a;a[1]=3;return a[1];}")
example("slots partial failure","CX2007",arrays+"int f(){A a;a[1]=3;return a[0];}")
example("slots assigned full","",arrays+"int f(){A a;for(int i=0;i<1;++i){} a={1,2,3,4,5};return a[1];}")
example("slots branches","CX2007",arrays+"int f(bool b){A a;if(b)a.at(0)=1;return a.front();}")
example("slots all branches","",arrays+"int f(bool b){A a;if(b)a.at(0)=1;else a[0]=2;return a.front();}")
example("slots back","CX2007",arrays+"int f(){A a;a.front()=4;return a.back();}")
example("slots back ok","",arrays+"int f(){A a;a.back()=2;return a.at(4);}")
example("slots read before store","CX2007",arrays+"int f(){A a;a[2]=a[2]+2;return a.at(2);}")
example("slots increment","CX2007",arrays+"int f(){A a;++a[2];return a.at(2);}")
example("slots unknown element","CX2007",arrays+"int f(unsigned i){A a;a[2]=1;return a.at(i);}")
example("slots copied early","CX2007",arrays+"int f(){A a;a[1]=3;auto b=a;return b[1];}")
example("slots copied full","",arrays+"int f(){std::array<int,2> a;a[0]=3;a[1]=5;auto b=a;return b[1];}")
example("slots size needs no initialization","",arrays+"bool f(){A a;return a.size()==5;}")
example("slots fill","",arrays+"int f(){A a;a.fill(4);return a[2];}")
example("slots invalid constant at","CX3001",arrays+"int f(){A a;a[6]=4;return 0;}")
bounded("slots dangling destructor","CX3003",vectors+
        "struct D{V& a;~D(){a.clear();}};int f(V& a,unsigned i){if(i>=a.size())return 0;{D d{a};}return a[i];}")
bounded("slots before destructor","",vectors+
        "struct D{V& a;~D(){a.clear();}};int f(V& a,unsigned i){D d{a};if(i>=a.size())return 0;return a[i];}")
bounded("slots mutable alias invalid","CX3003",arrays+
        "void resize(std::span<int>& v);int f(std::span<int> v,unsigned i){if(i>=v.size())return 0;resize(v);return v[i];}")
bounded("slots mixed dynamic","",vectors+
        "int f(V& a,unsigned i){if(i>=a.size())return 0;int x=a[i];return x;}")
bounded("slots unchecked still fails","CX3003",vectors+
        'int f(V& a,unsigned i){[[cx::unsafe("pointer_deref")]]{return a[i];}}')
bounded("slots backedge invalidation","CX3003",vectors+
        'int f(V& a,unsigned i,bool b){if(i>=a.size())return 0;while(b){int x=a[i];a.clear();b=x==0;}return 0;}')

def evaluate(i,case,opt,tmp):
    name,expect,source,extra,run = case
    path=tmp/str(i)
    path.mkdir()
    (path/"case.cpp").write_text(source+"\n",encoding="utf-8")
    exe=path/("subject.exe" if os.name=="nt" else "subject")
    flags=list(extra)
    if "--verified" not in flags:
        flags.append("--strict")
    args=[str(opt.cxc),"-std=c++"+str(opt.cpp),*flags,"-fdiagnostics-color=never",
          "-fcx-safety-report=events.jsonl","case.cpp"]
    args+=["-fsyntax-only"] if run is None else ["-o",str(exe)]
    result=subprocess.run(args,cwd=path,capture_output=True,encoding="utf-8",errors="replace",timeout=240)
    error=result.stderr
    bad="internal compiler error" in error.lower() or result.returncode<0
    status=result.returncode
    log=path/"events.jsonl"
    events=[json.loads(row) for row in log.read_bytes().splitlines()] if log.exists() else []
    codes={e.get("code") for e in events if e.get("kind")=="diagnostic"}
    ok=bool((status and (expect in codes or expect=="-W" and "[-W" in error)) if expect
            else not status and events and events[0]["kind"]=="policy" and events[-1]["kind"]=="summary")
    if expect=="-":
        ok=bool(status and "[CX1110]" in error)
    if expect=="--flag":
        ok=bool(status and "incompatible safety override" in error)
    if name=="multiple UB diagnostics":
        ok=ok and {"CX3001","CX3004"}<=codes
    if name.startswith("thread payload "):
        categories=[e.get("category") for e in events if e.get("kind")=="block"]
        grants={"address grant":"concurrency","erased grant":"concurrency",
                "different grant":"pointer_deref","grant still checks dereference":"concurrency"}
        grant=grants.get(name[len("thread payload "):])
        ok=ok and categories==([grant] if grant else []) and codes==({expect} if expect else set())
    if name.startswith("range cursor "):
        # A diagnostic on the hidden cursor must never satisfy a negative
        # test for a handwritten operation in the same macro expansion.
        if name in ("range cursor raw member iterator", "range cursor raw ADL iterator",
                    "range cursor unrelated template"):
            expected_codes={"CX1003", "CX1004"}
        else:
            expected_codes={expect} if expect else set()
        categories=[e.get("category") for e in events if e.get("kind")=="block"]
        expected_grants=["pointer_deref"] if name=="range cursor separate grant" else []
        ok=ok and codes==expected_codes and categories==expected_grants
    if bad: ok=False
    execution=None
    if run is not None and ok:
        executed=subprocess.run([str(exe)],cwd=path,capture_output=True,timeout=30)
        execution=executed.returncode
        if run=="trap":
            if os.name=="nt":
                ok=execution in (3,0xc000001d,0xc0000409,-1073741795,-1073740791)
            else:
                ok=execution in (-4,-5,-6,-8)
        else:
            ok=execution==run and executed.stdout.splitlines()==[b"1",b"2",b"3"]
    entry={"name":name,"ok":ok,"requested":expect or "accept","codes":sorted(codes),
           "compile":status,"execute":execution}
    if not ok:
        print("FAILED",name,"expected",expect or "accept","received",status,execution,
              error[:540],flush=True)
        entry["error"]=error[:1400]
    return entry

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxc",type=Path,required=True)
    parser.add_argument("--json",type=Path,required=True)
    parser.add_argument("--jobs",type=int,default=3)
    parser.add_argument("--cpp",type=int,choices=[23,26,29],default=29)
    parser.add_argument("--filter",default="")
    opt=parser.parse_args()
    opt.cxc=opt.cxc.resolve(strict=True)
    if os.name=="posix":
        import resource
        resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    if os.name=="nt":
        import ctypes
        ctypes.windll.kernel32.SetErrorMode(3)
    selected=[(i,c) for i,c in enumerate(cases) if opt.filter in c[0]
              and (opt.cpp == 29 or not c[0].startswith(
                  ("generated unreachable", "optional reference C++29 ")))
              and (opt.cpp >= 26 or not c[0].startswith(
                  ("static promotion ", "thread payload extra C++26 ", "callable view ",
                   "optional reference ")))]
    if not selected or opt.jobs<1: parser.error("empty test selection")
    opt.json.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=opt.json.parent,prefix="CX safety ") as td:
        with cf.ThreadPoolExecutor(max_workers=opt.jobs) as pool:
            rows=list(pool.map(lambda task:evaluate(*task,opt,Path(td)),selected))
    result=dict(schema="cxc.safety.tests.v1",cpp=opt.cpp,total=len(rows),
                passed=sum(r["ok"] for r in rows),tests=rows)
    opt.json.write_text(json.dumps(result,indent=2)+"\n",encoding="utf-8")
    print(result["passed"],"/",result["total"],flush=True)
    return int(result["passed"]!=len(rows))

if __name__=="__main__":
    sys.exit(main())
