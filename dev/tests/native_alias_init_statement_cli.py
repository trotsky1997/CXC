# SPDX-License-Identifier: Apache-2.0
"""P2360R0 C++23 alias init-statement scope."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
constexpr int check(int n) {
    using T=long;
    int acc=0;
    if (using T=int; T(n)>0) {
        static_assert(__is_same(T,int));
        T v=n; acc+=v;
    } else {
        static_assert(__is_same(T,int));
        T v=-n; acc+=v;
    }
    static_assert(__is_same(T,long));
    switch (using K=int; K(n)>0?1:0) {
    case 1: {K v=2;acc+=v;break;}
    default: {K v=3;acc+=v;break;}
    }
    int a[3]={1,2,3};
    for (using I=int; I v:a) acc+=v;
    for (using N=int; acc<N(20); acc+=N(1)) {
        static_assert(__is_same(N,int));
        N delta=1; acc+=delta;
    }
    return acc;
}
"""
BODY="""
static_assert(check(4)==20 && check(-4)==21);
extern "C" int exercise(int n) {
    return check(n)==(n>0 ? ((n+8<20)?20+(n%2):n+8) :
            ((-n+9<20)?20+((-n+9)%2):-n+9)) ? 0:1;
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
        src=d/'alias-init.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'alias-init.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(4)||exercise(-4)||exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('if_scope','void bad(){if(using K=int;true){} K x=1;}'),('range_scope','void bad(){int a[1]={1};for(using I=int;I x:a){} I y=1;}'),('switch_scope','void bad(){switch(using S=int;0){} S x=1;}'),('ordinary_scope','void bad(){for(using I=int;false;){} I y=1;}'),('not_alias','namespace X{} void bad(){for(using namespace X;false;){}}')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and bool(r.stderr),(name,r.stderr)
        print('NATIVE_ALIAS_INIT_STATEMENT_PASS')
if __name__=='__main__':
    main()
