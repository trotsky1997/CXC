# SPDX-License-Identifier: Apache-2.0
"""P2448R2 C++23 explicit defaulted constexpr destructor with runtime-only member."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
struct Inner {
    int* n;
    constexpr explicit Inner(int* p):n(p){}
    ~Inner(){++*n;}
};
struct Box {
    Inner item;
    constexpr explicit Box(int* p):item(p){}
    constexpr ~Box()=default;
};
struct Good {
    int* n;
    constexpr ~Good(){++*n;}
};
struct GoodBox {
    Good item;
    constexpr ~GoodBox()=default;
};
constexpr bool control(){
    int n=0; {GoodBox box{{&n}};} return n==1;
}
constexpr bool bad_destroy(){
    int n=0; {Box b(&n);} return n==1;
}
"""
BODY="""
static_assert(control());
extern "C" int exercise(int n){
    int count=n;
    { Box a(&count); {Box b(&count);} if(count!=n+1) return 1; }
    return count==n+2 ? 0:2;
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
        src=d/'defaulted-destructor.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'defaulted-destructor.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('destroy','static_assert(bad_destroy());'),('virtual_base','struct V{}; struct D:virtual V{constexpr ~D()=default;};'),('indirect_virtual_base','struct V{}; struct I:virtual V{}; struct D:I{constexpr ~D()=default;};')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('constant expression' in r.stderr or 'constexpr' in r.stderr or 'virtual base' in r.stderr),(name,r.stderr)
        print('NATIVE_CONSTEXPR_DEFAULTED_DESTRUCTOR_PASS')
if __name__=='__main__':
    main()
