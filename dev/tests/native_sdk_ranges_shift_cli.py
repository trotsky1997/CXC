# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK shift algorithms and retained subranges."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <algorithm>
#if !defined(__cpp_lib_shift) || __cpp_lib_shift < 202202L
#error actual ranges shift SDK feature not enabled
#endif
template<class R> concept CanShift=requires(R& r){std::ranges::shift_left(r,1);std::ranges::shift_right(r,1);};
static_assert(CanShift<int[4]>);
static_assert(!CanShift<const int[4]>);
constexpr bool check(int d){
    int a[4]={d,d+1,d+2,d+3};
    auto l=std::ranges::shift_left(a,1);
    if(l.begin()!=a || l.end()!=a+3 || a[0]!=d+1 || a[1]!=d+2 || a[2]!=d+3)return false;
    int b[4]={d,d+1,d+2,d+3};
    auto r=std::ranges::shift_right(b,b+4,2);
    if(r.begin()!=b+2 || r.end()!=b+4 || b[2]!=d || b[3]!=d+1)return false;
    int c[4]={d,d+1,d+2,d+3};
    auto z=std::ranges::shift_left(c,0);
    auto e=std::ranges::shift_right(c,4);
    return z.begin()==c && z.end()==c+4 && e.empty() && c[0]==d && c[1]==d+1 && c[2]==d+2 && c[3]==d+3;
}
static_assert(check(4));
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
    p.add_argument('--sdk-lib',required=True,type=Path)
    a=p.parse_args()
    if not (a.sdk_lib/'libstdc++.so').is_file():
        p.error('actual SDK libstdc++.so required')
    if not (a.cxx_include/'algorithm').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <algorithm> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'ranges_shift.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'ranges_shift.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('const_left','std::ranges::shift_left(a,1)'),('const_right','std::ranges::shift_right(a,1)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){const int a[2]={1,2};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'no matching constructor' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_RANGES_SHIFT_PASS')
if __name__=='__main__':
    main()
