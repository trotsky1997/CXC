# SPDX-License-Identifier: Apache-2.0
"""Native C++20 explicit(bool) construction and conversion choice."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
template<bool B> struct Box {
    int n;
    constexpr explicit(B) Box(int x):n(x){}
};
template<bool B> struct Conv {
    int n;
    constexpr explicit(B) operator int() const {return n;}
};
struct Always {
    int n;
    constexpr explicit(true) Always(int x):n(x){}
};
struct Implicit {
    int n;
    constexpr explicit(false) Implicit(int x):n(x){}
};
template<class T> struct Sized {
    int n;
    constexpr explicit(sizeof(T)>1) Sized(int x):n(x){}
};
"""
BODY="""
static_assert(__is_constructible(Box<true>,int));
static_assert(__is_constructible(Box<false>,int));
static_assert(!__is_convertible(int,Box<true>));
static_assert(__is_convertible(int,Box<false>));
static_assert(!__is_convertible(Conv<true>,int));
static_assert(__is_convertible(Conv<false>,int));
static_assert(!__is_convertible(int,Always));
static_assert(__is_convertible(int,Implicit));
static_assert(!__is_convertible(int,Sized<int>));
static_assert(__is_convertible(int,Sized<char>));
constexpr int value(int n){
    Box<true> a(n);
    Box<false> b=n+1;
    Conv<true> c{n+2};
    Conv<false> d{n+3};
    Always e(n+4);
    Implicit f=n+5;
    Sized<int> g(n+6);
    Sized<char> h=n+7;
    int j=d;
    return a.n+b.n+static_cast<int>(c)+j+e.n+f.n+g.n+h.n;
}
static_assert(value(3)==52);
extern "C" int exercise(int n){return value(n)==8*n+28?0:1;}
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'explicit.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'explicit.o'
        r=subprocess.run(profile+['-std=c++20','-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source,diag in [
            ('ctor','void bad(){Box<true> x=3;}','no constructor for the initialization'),
            ('conv','int bad(Conv<true> x){return x;}','invalid implicit conversion'),
            ('nonconstant','int flag;struct Bad{explicit(flag) Bad(int);};','constant expression')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '-std=c++20', str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and diag in r.stderr,(name,r.stderr)
        print('CONDITIONAL_EXPLICIT_PASS')
if __name__=='__main__':
    main()
