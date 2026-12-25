# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK bounded enumerate index/reference semantics and composition."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#ifndef __cpp_lib_ranges_enumerate
#error actual ranges enumerate SDK feature not enabled
#endif
using V=decltype(std::declval<int(&)[4]>() | std::views::enumerate);
template<class T> concept CanEnumerate=requires(T& x){std::views::enumerate(x);};
"""
BODY="""
static_assert(std::ranges::sized_range<V>);
static_assert(std::ranges::random_access_range<V>);
static_assert(CanEnumerate<int[4]> && !CanEnumerate<int>);
constexpr bool check(int n){
    int a[4]={n,n+1,n+2,n+3};
    auto v=a | std::views::enumerate;
    if(v.size()!=4) return false;
    int i=0;
    for(auto item:v){
        if(std::get<0>(item)!=i || std::get<1>(item)!=n+i) return false;
        std::get<1>(item)+=10;
        ++i;
    }
    if(i!=4 || a[0]!=n+10 || a[3]!=n+13) return false;
    auto tail=a | std::views::drop(2) | std::views::enumerate;
    auto first=*tail.begin();
    auto empty=a | std::views::take(0) | std::views::enumerate;
    return tail.size()==2 && std::get<0>(first)==0 &&
        std::get<1>(first)==n+12 && empty.size()==0 && empty.begin()==empty.end();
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
        src=d/'enumerate.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'enumerate.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('enumerate','std::views::enumerate(n)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_RANGES_ENUMERATE_PASS')
if __name__=='__main__':
    main()
