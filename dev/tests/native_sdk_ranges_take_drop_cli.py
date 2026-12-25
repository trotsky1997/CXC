# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK bounded take/drop, clamping and empty ranges."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#ifndef __cpp_lib_ranges
#error actual ranges SDK feature not enabled
#endif
using V=decltype(std::declval<int(&)[4]>() | std::views::drop(1) | std::views::take(2));
template<class T> concept CanTake=requires(T& x){std::views::take(x,2);};
template<class T> concept CanDrop=requires(T& x){std::views::drop(x,2);};
"""
BODY="""
static_assert(std::ranges::sized_range<V>);
static_assert(std::ranges::random_access_range<V>);
static_assert(__is_same(std::ranges::range_reference_t<V>,int&));
static_assert(CanTake<int[4]> && !CanTake<int>);
static_assert(CanDrop<int[4]> && !CanDrop<int>);
constexpr bool check(int n){
    int a[4]={n,n+1,n+2,n+3};
    auto v=a | (std::views::drop(1) | std::views::take(2));
    if(v.size()!=2) return false;
    int sum=0,count=0;
    for(int x:v){sum+=x;++count;}
    if(count!=2 || sum!=2*n+3) return false;
    *v.begin()=n+8;
    auto empty_take=a | std::views::take(0);
    auto empty_drop=a | std::views::drop(9);
    auto all=a | std::views::take(9);
    auto tail=a | std::views::drop(9) | std::views::take(2);
    return a[1]==n+8 && a[3]==n+3 && empty_take.size()==0 &&
        empty_take.begin()==empty_take.end() && empty_drop.size()==0 &&
        empty_drop.begin()==empty_drop.end() && all.size()==4 &&
        tail.size()==0 && tail.begin()==tail.end();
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
        src=d/'take.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'take.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('take','std::views::take(n,2)'),('drop','std::views::drop(n,2)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_RANGES_TAKE_DROP_PASS')
if __name__=='__main__':
    main()
