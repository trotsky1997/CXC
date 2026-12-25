# SPDX-License-Identifier: Apache-2.0
"""C++23 corresponding implicit object parameters with different cv."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

BODY="""
struct S {
    constexpr int f(int x) const {return x+1;}
    constexpr int f(int x)&& {return x+2;}
};
template<class T> struct R {
    constexpr int f(T x)&& {return x+2;}
    constexpr int f(T x) const {return x+1;}
};
struct L {
    constexpr int f(int x) {return x+3;}
    constexpr int f(int x) const & {return x+4;}
};
constexpr bool check(int n){
    S a; const S b{};
    R<int> r; const R<int> cr{};
    L l; const L cl{};
    return a.f(n)==n+1 && b.f(n)==n+1 && S{}.f(n)==n+2 &&
        static_cast<const S&&>(b).f(n)==n+1 &&
        r.f(n)==n+1 && cr.f(n)==n+1 && R<int>{}.f(n)==n+2 &&
        l.f(n)==n+3 && L{}.f(n)==n+3 && cl.f(n)==n+4;
}
static_assert(check(3));
extern "C" int exercise(int n){return check(n)?0:1;}
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'mixed.cpp'
        src.write_text(BODY,encoding='ascii')
        obj=d/'mixed.o'
        r=subprocess.run(profile+['-std=c++23','-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for standard,name,source,diag in [
            ('c++20','old','struct S{int f(int) const;int f(int)&&;};','some with a ref-qualifier'),
            ('c++23','same_cv_lvalue','struct S{int f(int);int f(int)&;};','some with a ref-qualifier'),
            ('c++23','same_cv_rvalue','struct S{int f(int) const;int f(int) const&&;};','some with a ref-qualifier'),
            ('c++23','reverse','struct S{int f(int)&&;int f(int);};','some with a ref-qualifier'),
            ('c++23','static','struct S{static int f(int);int f(int) const&&;};','static and a non-static')]:
            bad=d/(name+'.cpp')
            bad.write_text(source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], '-std='+standard, str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and diag in r.stderr,(name,r.stderr)
        print('MIXED_CV_REF_OVERLOAD_PASS')
if __name__=='__main__':
    main()
