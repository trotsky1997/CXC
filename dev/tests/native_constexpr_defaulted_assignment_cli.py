# SPDX-License-Identifier: Apache-2.0
"""P2448R2 C++23 explicit defaulted constexpr assignment with runtime-only member."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
struct Inner {
    int n;
    Inner& operator=(const Inner& x){n=x.n+1;return *this;}
    Inner& operator=(Inner&& x){n=x.n+2;return *this;}
};
struct Box {
    Inner item;
    constexpr Box& operator=(const Box&)=default;
    constexpr Box& operator=(Box&&)=default;
};
struct Trivial {
    int n;
    constexpr Trivial& operator=(const Trivial&)=default;
};
constexpr bool control(){
    Trivial a{1},b{3};a=b;return a.n==3;
}
constexpr bool bad_copy(){
    Box a{{0}},b{{5}};a=b;return a.item.n==6;
}
constexpr bool bad_move(){
    Box a{{0}},b{{5}};a=static_cast<Box&&>(b);return a.item.n==7;
}
"""
BODY="""
static_assert(control());
extern "C" int exercise(int n){
    Box a{{0}},b{{n}},c{{n+3}};
    Box& cr=(a=b);
    if(&cr!=&a || a.item.n!=n+1 || b.item.n!=n) return 1;
    Box& mr=(a=static_cast<Box&&>(c));
    return &mr==&a && a.item.n==n+5 && c.item.n==n+3 ? 0:2;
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
        src=d/'defaulted-assignment.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'defaulted-assignment.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('copy','static_assert(bad_copy());'),('move','static_assert(bad_move());')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('constant expression' in r.stderr or 'constexpr' in r.stderr),(name,r.stderr)
        print('NATIVE_CONSTEXPR_DEFAULTED_ASSIGNMENT_PASS')
if __name__=='__main__':
    main()
