# SPDX-License-Identifier: Apache-2.0
"""Local inherited constructors of dependent enclosing class template."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
template<class T> struct V {
    struct Base {
        T x;
        constexpr explicit Base(T n):x(n){}
    };
    template<class U> constexpr T f(U n){
        struct Local:Base {
            using Base::Base;
        };
        Local x(n);
        return x.x;
    }
};
struct Known {int x; constexpr explicit Known(int n):x(n){}};
template<class T> constexpr int known(T n) {
    struct Local:Known {using Known::Known;};
    Local l(n);
    return l.x;
}
"""
BODY="""
static_assert(V<int>{}.f(3)==3 && V<long>{}.f(4)==4 && known(5)==5);
extern "C" int exercise(int n){
    return V<int>{}.f(n)==n && V<long>{}.f(n)==n && known(n)==n ? 0:1;
}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++23']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'local-inherited.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'local-inherited.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('unrelated','template<class T> void bad(){struct Local{using Known::Known;};}'),('indirect','struct Middle:Known{using Known::Known;}; template<class T> void bad(){struct Local:Middle{using Known::Known;};}'),('instantiated_wrong','template<class T>struct C{struct A{A(int);};struct B{B(int);};template<class U>void f(U){struct L:A{using B::B;};}};void bad(){C<int>{}.f(1);}') ]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'direct base' in r.stderr,(name,r.stderr)
        print('NATIVE_LOCAL_INHERITED_CONSTRUCTOR_PASS')
if __name__=='__main__':
    main()
