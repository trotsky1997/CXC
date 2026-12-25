# SPDX-License-Identifier: Apache-2.0
"""P1064R0 constexpr virtual call with known dynamic type."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
struct Base {
    int n;
    constexpr explicit Base(int x):n(x){}
    virtual constexpr int value()const{return n+1;}
};
struct Derived:Base {
    constexpr explicit Derived(int x):Base(x){}
    constexpr int value()const override{return n+2;}
};
constexpr int read(const Base& b){return b.value();}
constexpr bool check(int n){
    Base b(n); Derived d(n);
    return read(b)==n+1 && read(d)==n+2 && d.Base::value()==n+1;
}
"""
BODY="""
static_assert(check(3));
extern "C" int exercise(int n){return check(n)?0:1;}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    a=p.parse_args()
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux','-std=c++23']
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'virtual.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'virtual.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('unknown','int f(const Base& b){constexpr int n=b.value();return n;}')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('constant expression' in r.stderr or 'constexpr' in r.stderr or 'virtual' in r.stderr),(name,r.stderr)
        print('NATIVE_CONSTEXPR_VIRTUAL_KNOWN_PASS')
if __name__=='__main__':
    main()
