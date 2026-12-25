# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK bounded slide overlapping runtime-sized windows."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#if !defined(__cpp_lib_ranges_slide) || __cpp_lib_ranges_slide < 202202L
#error actual ranges slide SDK feature not enabled
#endif
using V=decltype(std::declval<int(&)[5]>() | std::views::slide(3));
template<class T> concept CanSlide=requires(T& x){std::views::slide(x,3);};
"""
BODY="""
static_assert(std::ranges::sized_range<V>);
static_assert(std::ranges::random_access_range<V>);
static_assert(CanSlide<int[5]> && !CanSlide<int>);
constexpr bool check(int n){
    int a[5]={n,n+1,n+2,n+3,n+4};
    auto v=a | std::views::slide(3);
    if(v.size()!=3) return false;
    int row=0;
    for(auto part:v){
        if(part.size()!=3) return false;
        int col=0;
        for(int x:part){if(x!=n+row+col) return false;++col;}
        if(col!=3) return false;
        ++row;
    }
    if(row!=3) return false;
    auto first=*v.begin();
    first[1]=n+10;
    auto second=*(v.begin()+1);
    if(*second.begin()!=n+10 || a[1]!=n+10) return false;
    auto all=a | std::views::slide(5);
    auto excess=a | std::views::slide(6);
    auto single=a | std::views::slide(1);
    auto empty=a | std::views::take(0) | std::views::slide(2);
    return all.size()==1 && (*all.begin()).size()==5 &&
        excess.size()==0 && excess.begin()==excess.end() &&
        single.size()==5 && empty.size()==0 && empty.begin()==empty.end();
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
        src=d/'slide.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'slide.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('slide','std::views::slide(n,2)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_RANGES_SLIDE_PASS')
if __name__=='__main__':
    main()
