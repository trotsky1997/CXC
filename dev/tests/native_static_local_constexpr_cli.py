# SPDX-License-Identifier: Apache-2.0
"""P2647R1 bounded block static constexpr constant evaluation and identity."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
struct Point {int x,y;};
constexpr const int* addr() {
    static constexpr int v=7;
    return &v;
}
constexpr int read(int n) {
    static constexpr Point p{3,5};
    static constexpr int values[]={11,13,17};
    static const int c=2;
    return n+p.x+p.y+values[1]+*addr()+c;
}
constexpr int unselected(int n) {
    if(n==0) return 8;
    static int mutable_local=4;
    return mutable_local;
}
"""
BODY="""
static_assert(*addr()==7 && addr()==addr());
static_assert(read(2)==32 && unselected(0)==8);
extern "C" int exercise(int n) {
    return read(n)==n+30 && addr()==addr() && *addr()==7 &&
        unselected(0)==8 && unselected(1)==4 ? 0:1;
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
        src=d/'static-local.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'static-local.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('mutable','static_assert(unselected(1)==4);'),('parameter','constexpr int bad(int n){static constexpr int x=n;return x;}'),('dynamic_const','constexpr int bad(int n){static const int x=n;return x;} static_assert(bad(1)==1);')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('constant expression' in r.stderr or 'constant-initialized' in r.stderr),(name,r.stderr)
        print('NATIVE_STATIC_LOCAL_CONSTEXPR_PASS')
if __name__=='__main__':
    main()
