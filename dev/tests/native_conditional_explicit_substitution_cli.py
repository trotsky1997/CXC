# SPDX-License-Identifier: Apache-2.0
"""P0892R2 contextual bool and immediate-context explicit substitution."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
struct X {
    int n;
    template<class U> explicit(sizeof(U)>1) constexpr X(U x):n(x){}
};
struct Conv {
    int n;
    template<class U> explicit(sizeof(U)>1) constexpr operator U() const {return static_cast<U>(n);}
};
struct Flag {bool b; constexpr explicit operator bool() const{return b;}};
struct E {constexpr explicit(Flag{true}) E(int){}};
struct N {constexpr explicit(Flag{false}) N(int){}};
struct Yes {
    static constexpr bool flag=false;
    int n;
    constexpr operator int() const {return n;}
};
struct No {
    int n;
    constexpr operator int() const {return n;}
};
struct Choice {
    int n;
    template<class T> explicit(T::flag) constexpr Choice(T t):n(t.n){}
    constexpr Choice(int x):n(-x){}
};
template<class T> struct Guide {int n;constexpr Guide(int x):n(x){}};
Guide(int)->Guide<long>;
template<class U> explicit(U::flag) Guide(U)->Guide<U>;
"""
BODY="""
static_assert(__is_constructible(X,int));
static_assert(!__is_convertible(int,X));
static_assert(__is_convertible(char,X));
static_assert(!__is_convertible(Conv,int));
static_assert(__is_convertible(Conv,char));
static_assert(!__is_convertible(int,E));
static_assert(__is_convertible(int,N));
static_assert(Choice(Yes{3}).n==3);
static_assert(Choice(No{4}).n==-4);
constexpr Guide g(Yes{5});
constexpr Guide h(No{6});
static_assert(__is_same(decltype(g),const Guide<Yes>));
static_assert(__is_same(decltype(h),const Guide<long>));
static_assert(g.n==5 && h.n==6);
constexpr int check(int n){
    X x(n); X y=static_cast<char>(3);
    Conv c{n}; char d=c;
    Choice a(Yes{n});Choice b(No{n});
    return x.n+y.n+static_cast<int>(c)+d+a.n+b.n;
}
static_assert(check(3)==12);
extern "C" int exercise(int n){return check(n)==3*n+3?0:1;}
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'conditional.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'conditional.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,invalid,diag in [
            ('free','explicit(false) void f();','explicit requires a constructor or conversion declaration'),
            ('member','struct S{explicit(false) void f();};','explicit requires a constructor or conversion declaration'),
            ('narrow','struct S{explicit(2) S(int);};','narrowed by conversion to bool'),
            ('float','struct S{explicit(0.0) S(int);};','no converted constant expression'),
            ('outside','struct S{S(int);}; explicit(false) S::S(int){}','explicit requires a constructor or conversion declaration')]:
            bad=d/(name+'.cpp')
            bad.write_text(invalid+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode>0 and diag in r.stderr,(name,r.returncode,r.stderr)
        print('CONDITIONAL_EXPLICIT_SUBSTITUTION_PASS')
if __name__=='__main__':
    main()
