# SPDX-License-Identifier: Apache-2.0
"""P0892R2 synthesized constructor deduction-guide explicit conditions."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
template<class T=long> struct G {
    long n;
    constexpr explicit(sizeof(T)>1) G(T x, int=0):n(x+10){}
    constexpr G(long x):n(x+20){}
};
template<class T=long> struct H {
    long n;
    static constexpr bool flag=sizeof(T)>1;
    constexpr explicit(flag) H(T x, int=0):n(x+30){}
    constexpr H(long x):n(x+40){}
};
template<class T> struct M {
    int n;
    template<class U>
    constexpr explicit(sizeof(T)>1 && sizeof(U)>1) M(U x,T y):n(x+y){}
};
"""
BODY="""
constexpr G a=3;
constexpr G b(3);
constexpr G c='a';
static_assert(__is_same(decltype(a),const G<long>));
static_assert(__is_same(decltype(b),const G<int>));
static_assert(__is_same(decltype(c),const G<char>));
static_assert(a.n==23 && b.n==13 && c.n=='a'+10);
constexpr H h=3;
constexpr H i(3);
static_assert(__is_same(decltype(h),const H<long>));
static_assert(__is_same(decltype(i),const H<int>));
static_assert(h.n==43 && i.n==33);
constexpr M m{3,4};
constexpr M k={3,static_cast<char>(4)};
constexpr M l={static_cast<char>(3),4};
static_assert(__is_same(decltype(m),const M<int>));
static_assert(__is_same(decltype(k),const M<char>));
static_assert(__is_same(decltype(l),const M<int>));
static_assert(m.n==7 && k.n==7 && l.n==7);
extern "C" int exercise(int x) {
    G a=x; G b(x);H h=x;H i(x);
    M m{x,4};M k={x,static_cast<char>(4)};M l={static_cast<char>(3),x};
    return a.n==x+20 && b.n==x+10 && h.n==x+40 && i.n==x+30 &&
        m.n==x+4 && k.n==x+4 && l.n==x+3 ? 0:1;
}
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++20']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'guide.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'guide.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(CLASSES+'M m={3,4};\n',encoding='ascii')
        r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'explicit deduction guide selected in copy-list initialization' in r.stderr,r.stderr
        print('CONDITIONAL_EXPLICIT_SYNTHESIZED_GUIDE_PASS')
if __name__=='__main__':
    main()
