# SPDX-License-Identifier: Apache-2.0
"""P0892R2 constructor copy-list selected candidate and bool constants."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
struct C {
    int n;
    template<class T> explicit((sizeof(T)>1)) constexpr C(T x):n(x+1){}
    constexpr C(long x):n(x+2){}
};
struct A {
    int n;
    constexpr explicit(1) A(int x):n(x){}
};
struct B {
    int n;
    constexpr explicit(0) B(int x):n(x){}
};
"""
BODY="""
constexpr C x=3; // non-explicit fallback after deduction
constexpr C y{3}; // exact explicit candidate allowed by direct-list
constexpr C z={'a'}; // exact false condition allowed by copy-list
constexpr A a{4};
constexpr B b={5};
static_assert(x.n==5 && y.n==4 && z.n=='a'+1 && a.n==4 && b.n==5);
extern "C" int exercise(int n){
    C x=n;C y{n};C z={static_cast<char>(3)};
    A a{n};B b={n};
    return x.n==n+2 && y.n==n+1 && z.n==4 && a.n==n && b.n==n ? 0:1;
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
        src=d/'copy-list.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'copy-list.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('selected','C c={3};'),('constant','A a={3};')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'explicit' in r.stderr,(name,r.stderr)
        print('CONDITIONAL_EXPLICIT_COPY_LIST_PASS')
if __name__=='__main__':
    main()
