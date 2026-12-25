# SPDX-License-Identifier: Apache-2.0
"""P2324R2 C++23 labels at end of compound statement."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
void named(int& n){
    if(n!=0) goto done;
    n=5;
done:
}
constexpr int select(int n){
    switch(n){
    case 0: n=3;break;
    case 1:
    default:
    }
    return n;
}
int stacked(int n){
    {
        if(n>0) goto one;
        n=4;
one:
two:
    }
    return n;
}
"""
BODY="""
static_assert(select(0)==3 && select(1)==1 && select(9)==9);
extern "C" int exercise(int n){
    int zero=0,i=n;
    named(zero);named(i);
    return zero==5 && i==n && select(0)==3 && select(n)==n &&
        stacked(n)==(n>0?n:4) ? 0:1;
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
        src=d/'terminal-label.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'terminal-label.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('outside','void bad(){if(true) done: }'),('cross_init','void bad(){goto done; int x=1; done:}'),('case_outside','void bad(){case 1:}')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('syntax error' in r.stderr or 'case' in r.stderr or 'initializ' in r.stderr or 'jump' in r.stderr),(name,r.stderr)
        print('NATIVE_TERMINAL_LABEL_PASS')
if __name__=='__main__':
    main()
