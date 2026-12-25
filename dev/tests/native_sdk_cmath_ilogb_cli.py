# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK ilogb finite positive and negative overloads."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <cmath>
struct NotNumber {};
template<class T> concept CanILogb=requires(T v){std::ilogb(v);};
"""
BODY="""
static_assert(__is_same(decltype(std::ilogb(1.0)),int));
static_assert(__is_same(decltype(std::ilogb(1.0f)),int));
static_assert(__is_same(decltype(std::ilogb(1)),int));
static_assert(CanILogb<double> && CanILogb<float> && CanILogb<int>);
static_assert(!CanILogb<NotNumber>);
extern "C" int exercise(double x,int expected) {
    if(std::ilogb(x)!=expected) return 1;
    if(std::ilogb(float(x))!=expected) return 2;
    if(std::ilogb(-x)!=expected) return 3;
    return 0;
}
extern "C" int exercise_int(int x,int expected) {
    return std::ilogb(x)==expected ? 0:4;
}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    a=p.parse_args()
    if not (a.cxx_include/'cmath').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <cmath> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'ilogb.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'ilogb.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(double,int); extern "C" int exercise_int(int,int);\nint main(){return exercise(1.0,0)||exercise(3.5,1)||exercise(0.75,-1)||exercise(16.0,4)||exercise_int(7,2)||exercise_int(-16,4);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-lm','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('ilogb','std::ilogb(NotNumber{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_CMATH_ILOGB_PASS')
if __name__=='__main__':
    main()
