# SPDX-License-Identifier: Apache-2.0
"""P2448R2 C++23 explicit defaulted constexpr constructors with runtime-only member."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
struct Inner {
    int n;
    Inner():n(3){}
    constexpr Inner(int x):n(x){}
    Inner(const Inner& x):n(x.n+1){}
    Inner(Inner&& x):n(x.n+2){}
};
struct Box {
    Inner item;
    constexpr Box()=default;
    constexpr explicit Box(int n):item(n){}
    constexpr Box(const Box&)=default;
    constexpr Box(Box&&)=default;
};
struct Trivial {
    int n;
    constexpr Trivial():n(4){}
    constexpr Trivial(const Trivial&)=default;
};
constexpr bool control(){
    Box a(4);
    Trivial p; Trivial q(p); return a.item.n==4 && q.n==4;
}
constexpr bool bad_copy(){
    Box a(5); Box b(a); return b.item.n==6;
}
constexpr bool bad_move(){
    Box a(5); Box b(static_cast<Box&&>(a)); return b.item.n==7;
}
"""
BODY="""
static_assert(control());
extern "C" int exercise(int n){
    Box a;
    if(a.item.n!=3) return 1;
    Box b(n);
    Box c(b);
    Box d(static_cast<Box&&>(b));
    return c.item.n==n+1 && d.item.n==n+2 && b.item.n==n ? 0:2;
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
        src=d/'defaulted-constructor.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'defaulted-constructor.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('default','constexpr Box a;'),('copy','static_assert(bad_copy());'),('move','static_assert(bad_move());'),('virtual_base','struct V{}; struct D:virtual V{constexpr D()=default;};'),('indirect_virtual_base','struct V{}; struct I:virtual V{}; struct D:I{constexpr D()=default;};')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('constant expression' in r.stderr or 'constexpr' in r.stderr or 'virtual base' in r.stderr),(name,r.stderr)
        print('NATIVE_CONSTEXPR_DEFAULTED_CONSTRUCTOR_PASS')
if __name__=='__main__':
    main()
