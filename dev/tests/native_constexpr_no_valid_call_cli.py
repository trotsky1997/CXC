# SPDX-License-Identifier: Apache-2.0
"""P2448R2 C++23 constexpr function declaration with no constant invocation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
struct Runtime {
    int n;
    Runtime(int v):n(v+1){}
    ~Runtime(){}
};
int add(int x){return x+2;}
constexpr Runtime make(int n){return Runtime(n);}
constexpr int read(Runtime r){return r.n;}
constexpr int no_const_call(int n){return add(n);}
struct Wrap{
    Runtime item;
    constexpr Wrap(int n):item(n){}
    Wrap():item(5){}
    constexpr Wrap(char):Wrap(){}
};
"""
BODY="""
extern "C" int exercise(int n) {
    Runtime r=make(n);
    Wrap w(n); Wrap d(static_cast<char>(1));
    return r.n==n+1 && read(make(n))==n+1 && no_const_call(n)==n+2 &&
        w.item.n==n+1 && d.item.n==6 ? 0:1;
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
        src=d/'relaxed-decl.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'relaxed-decl.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('call','static_assert(no_const_call(3)==5);'),('return','constexpr Runtime r=make(3);'),('param','static_assert(read(make(3))==4);'),('ctor','constexpr Wrap w(3);'),('delegate','constexpr Wrap w(static_cast<char>(1));'),('virtual_base','struct Base{}; struct D:virtual Base{constexpr D(){}};')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('constant expression' in r.stderr or 'constexpr' in r.stderr or 'literal type' in r.stderr or 'virtual base' in r.stderr),(name,r.stderr)
        print('NATIVE_CONSTEXPR_NO_VALID_CALL_PASS')
if __name__=='__main__':
    main()
