# SPDX-License-Identifier: Apache-2.0
"""C++23 relaxed constexpr lambda parameter/result/local suitability."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

CLASSES="""
struct Runtime {
    int n;
    Runtime(int x):n(x+1){}
    ~Runtime(){}
};
constexpr auto maker=[](int n) constexpr->Runtime {return Runtime(n);};
constexpr auto reader=[](Runtime r) constexpr {return r.n;};
constexpr auto branch=[](bool fast,int n){
    if(fast) return n+2;
    Runtime r(n);
    return r.n;
};
"""
BODY="""
static_assert(branch(true,3)==5);
extern "C" int exercise(int n){
    return reader(maker(n))==n+1 && branch(true,n)==n+2 &&
        branch(false,n)==n+1 ? 0:1;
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
        src=d/'lambda-relaxed.cpp'
        src.write_text(CLASSES+BODY,encoding='ascii')
        obj=d/'lambda-relaxed.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,source in [('local','static_assert(branch(false,3)==4);'),('maker','constexpr Runtime r=maker(3);'),('reader','static_assert(reader(maker(3))==4);')]:
            bad=d/(name+'.cpp')
            bad.write_text(CLASSES+source+'\n',encoding='ascii')
            r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('constant expression' in r.stderr or 'constexpr' in r.stderr),(name,r.stderr)
        print('NATIVE_CONSTEXPR_LAMBDA_RELAXED_PASS')
if __name__=='__main__':
    main()
