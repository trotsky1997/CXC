# SPDX-License-Identifier: Apache-2.0
"""P2242R3 C++23 nonliteral locals and goto on unselected constexpr paths."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
struct RuntimeOnly {
    int n;
    RuntimeOnly(int v):n(v+1){}
    ~RuntimeOnly(){}
};
constexpr int maybe_runtime(bool fast,int n){
    if(fast) return n;
    RuntimeOnly r(n);
    return r.n;
}
constexpr int maybe_goto(bool fast,int n){
    if(fast) return n;
    goto later;
    return n+9;
later:
    return n+2;
}
"""
BODY="""
static_assert(maybe_runtime(true,3)==3 && maybe_goto(true,4)==4);
extern "C" int exercise(int n) {
    return maybe_runtime(true,n)==n && maybe_runtime(false,n)==n+1 &&
        maybe_goto(true,n)==n && maybe_goto(false,n)==n+2 ? 0:1;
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
        src=d/'relaxed.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'relaxed.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('runtime','static_assert(maybe_runtime(false,3)==4);'),('goto','static_assert(maybe_goto(false,3)==5);')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('constant expression' in r.stderr or 'constexpr' in r.stderr),(name,r.stderr)
        print('NATIVE_CONSTEXPR_RELAXED_BODY_PASS')
if __name__=='__main__':
    main()
