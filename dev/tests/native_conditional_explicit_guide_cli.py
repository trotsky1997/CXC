# SPDX-License-Identifier: Apache-2.0
"""P0892R2 declared deduction-guide conditional explicit."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
template<class T> struct G {int n; constexpr G(int x):n(x){}};
template<class T> explicit(sizeof(T)>1) G(T)->G<T>;
template<class T> struct F {T n; constexpr F(T x):n(x){}};
template<class T> explicit(sizeof(T)>1) F(T)->F<long>;
template<class T> struct N {int n; constexpr N(int x):n(x){}};
explicit(false) N(int)->N<int>;
template<class T> struct E {int n; constexpr E(int x):n(x){}};
explicit(true) E(int)->E<int>;
"""
BODY="""
constexpr G a(3);
constexpr G b='a';
constexpr F direct(4);
constexpr F implicit=5;
constexpr N n=6;
constexpr E e(7);
static_assert(__is_same(decltype(a),const G<int>));
static_assert(__is_same(decltype(b),const G<char>));
static_assert(__is_same(decltype(direct),const F<long>));
static_assert(__is_same(decltype(implicit),const F<int>));
static_assert(__is_same(decltype(n),const N<int>));
static_assert(__is_same(decltype(e),const E<int>));
static_assert(a.n==3 && b.n=='a' && direct.n==4 && implicit.n==5 && n.n==6 && e.n==7);
extern "C" int exercise(int x){
    G g(x); G h=static_cast<char>(3);
    F j(x); F k=x;
    N y=x; E z(x);
    return g.n==x && h.n==3 && j.n==x && k.n==x && y.n==x && z.n==x ? 0:1;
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
        for name,invalid,diag in [
            ('dependent_copy','G g=3;','no unique viable candidate'),
            ('nondependent_copy','E e=3;','no unique viable candidate'),
            ('copy_list','G g={3};','explicit deduction guide selected in copy-list initialization'),
            ('nonconstant','int flag; template<class T>struct Bad{Bad(int);}; explicit(flag) Bad(int)->Bad<int>;','constant expression')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+invalid+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and diag in r.stderr,(name,r.stderr)
        print('CONDITIONAL_EXPLICIT_GUIDE_PASS')
if __name__=='__main__':
    main()
