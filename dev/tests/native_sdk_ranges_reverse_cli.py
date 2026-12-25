# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK bounded reverse, double reverse, composition and empty ranges."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#ifndef __cpp_lib_ranges
#error actual ranges SDK feature not enabled
#endif
using V=decltype(std::declval<int(&)[4]>() | std::views::reverse);
template<class T> concept CanReverse=requires(T& x){std::views::reverse(x);};
"""
BODY="""
static_assert(std::ranges::sized_range<V>);
static_assert(std::ranges::random_access_range<V>);
static_assert(__is_same(std::ranges::range_reference_t<V>,int&));
static_assert(CanReverse<int[4]> && !CanReverse<int>);
constexpr bool check(int n){
    int a[4]={n,n+1,n+2,n+3};
    auto v=a | std::views::reverse;
    if(v.size()!=4 || *v.begin()!=n+3) return false;
    int i=3;
    for(int x:v){if(x!=n+i) return false;--i;}
    if(i!=-1) return false;
    *v.begin()=n+9;
    auto original=v | std::views::reverse;
    if(*original.begin()!=n || original.size()!=4 || a[3]!=n+9) return false;
    auto empty=a | std::views::take(0) | std::views::reverse;
    auto middle=a | std::views::reverse | std::views::drop(1) | std::views::take(2);
    return empty.size()==0 && empty.begin()==empty.end() &&
        middle.size()==2 && *middle.begin()==n+2 && middle[1]==n+1;
}
static_assert(check(3));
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
    if not (a.cxx_include/'ranges').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <ranges> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'reverse.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'reverse.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('reverse','std::views::reverse(n)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_RANGES_REVERSE_PASS')
if __name__=='__main__':
    main()
