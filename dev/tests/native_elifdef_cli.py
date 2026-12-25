# SPDX-License-Identifier: Apache-2.0
"""P2334R1 C++23 elifdef / elifndef conditional selection."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
#define KNOWN 7
#define EMPTY
#define ALIAS OTHER
#if 0
#error bad first
#elifdef KNOWN
constexpr int first=KNOWN;
#elifndef MISSING
#error bad later branch
#else
#error bad else branch
#endif
#if 0
#error bad first
#elifdef MISSING
#error bad defined branch
#elifndef MISSING
constexpr int second=2;
#else
#error bad else
#endif
#if 0
#error bad first
#elifdef EMPTY
constexpr int third=3;
#endif
#if 0
#elifdef ALIAS
constexpr int fourth=4;
#endif
#if 1
constexpr int fifth=5;
#elifndef MISSING
#error skipped branch
#endif
#if 0
#if 1
#error nested inactive
#elifdef KNOWN
#error nested inactive elif
#endif
#elif 0
#error second inactive
#elifndef MISSING
constexpr int sixth=6;
#endif
"""
BODY="""
static_assert(first==7 && second==2 && third==3 && fourth==4 && fifth==5 && sixth==6);
extern "C" int exercise(int n){
    return first+second+third+fourth+fifth+sixth+n==n+27 ? 0:1;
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
        src=d/'elifdef.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'elifdef.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('missing','#if 0\n#elifdef\n#endif'),('trailing','#if 0\n#elifndef MISSING EXTRA\n#endif'),('duplicate_else','#if 0\n#else\n#elifdef KNOWN\n#endif')]:
            bad=d/(name+'.cpp')
            bad.write_text(source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and bool(r.stderr),(name,r.stderr)
        print('NATIVE_ELIFDEF_PASS')
if __name__=='__main__':
    main()
