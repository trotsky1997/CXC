# SPDX-License-Identifier: Apache-2.0
"""C++23 static constexpr lambda locals and skipped mutable declaration."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
constexpr auto inferred=[](int n){static constexpr int v=3;return n+v;};
constexpr auto written=[](int n) constexpr{static constexpr int v=4;return n+v;};
constexpr auto branch=[](bool fast,int n){
    if(fast) return n+5;
    static int v=6;
    return n+v;
};
"""
BODY="""
static_assert(inferred(2)==5 && written(2)==6 && branch(true,2)==7);
extern "C" int exercise(int n){
    return inferred(n)==n+3 && written(n)==n+4 &&
        branch(true,n)==n+5 && branch(false,n)==n+6 ? 0:1;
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
        src=d/'lambda-static.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'lambda-static.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('mutable','static_assert(branch(false,3)==9);'),('bad_initializer','constexpr auto bad=[](int n) constexpr{static constexpr int x=n;return x;};')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('constant expression' in r.stderr or 'constexpr' in r.stderr),(name,r.stderr)
        print('NATIVE_CONSTEXPR_LAMBDA_STATIC_PASS')
if __name__=='__main__':
    main()
