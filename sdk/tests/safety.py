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
              and (opt.cpp == 29 or c[0] != "generated unreachable")]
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
