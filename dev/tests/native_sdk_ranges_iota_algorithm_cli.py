# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK bounded ranges::iota algorithm execution."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <numeric>
#if !defined(__cpp_lib_ranges_iota) || __cpp_lib_ranges_iota < 202202L
#error actual ranges iota algorithm SDK feature not enabled
#endif
template<class R> concept CanIota=requires(R& x){std::ranges::iota(x,0);};
static_assert(CanIota<int[3]>);
static_assert(!CanIota<const int[3]>);
constexpr bool check(int n){
    int a[3]={0,0,0};
    auto r=std::ranges::iota(a,n);
    if(r.out!=a+3 || r.value!=n+3 || a[0]!=n || a[1]!=n+1 || a[2]!=n+2) return false;
    auto s=std::ranges::iota(a+1,a+3,n+10);
    if(s.out!=a+3 || s.value!=n+12 || a[0]!=n || a[1]!=n+10 || a[2]!=n+11) return false;
    auto z=std::ranges::iota(a,a,n+20);
    return z.out==a && z.value==n+20 && a[0]==n;
}
static_assert(check(1));
"""
BODY="""
extern "C" int exercise(int n){return check(n)?0:1;}
"""
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--compiler',required=True,type=Path)
    p.add_argument('--elf-host-linker',required=True,type=Path)
    p.add_argument('--cxx-include',required=True,type=Path)
    p.add_argument('--target-include',required=True,type=Path)
    p.add_argument('--include',action='append',default=[],type=Path)
    a=p.parse_args()
    if not (a.cxx_include/'numeric').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <numeric> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'iota.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'iota.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+'void bad(){const int a[2]={};(void)std::ranges::iota(a,1);}\n',encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and ('no viable' in r.stderr or 'constraints' in r.stderr),r.stderr
        print('NATIVE_SDK_RANGES_IOTA_ALGORITHM_PASS')
if __name__=='__main__':
    main()
