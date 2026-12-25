# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK bounded ranges::iota_view concept and execution."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#ifndef __cpp_lib_ranges
#error actual ranges SDK feature not enabled
#endif
using V=decltype(std::views::iota(1,4));
template<class T> concept CanIota=requires(T x){std::views::iota(x,x);};
"""
BODY="""
static_assert(std::ranges::sized_range<V>);
static_assert(std::ranges::random_access_range<V>);
static_assert(CanIota<int>);
struct NoIncrement {};
static_assert(!CanIota<NoIncrement>);
constexpr bool check(){
    auto v=std::views::iota(1,4);
    int n=0;
    for(int x:v)n+=x;
    return n==6 && v.size()==3 && v.begin()[1]==2;
}
static_assert(check());
extern "C" int exercise(int n){
    auto v=std::views::iota(n,n+3);
    int result=0;
    for(int x:v)result+=x;
    return v.size()==3 && result==3*n+3 && v.begin()[1]==n+1 ? 0:1;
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
    if not (a.cxx_include/'ranges').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <ranges> and target c++config.h required')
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
        bad.write_text(PREFIX+'struct N{};void bad(){(void)std::views::iota(N{},N{});}\n',encoding='ascii')
        r=subprocess.run([profile[0], "emit", "editor-facts", *profile[1:], str(bad)],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0,r.stderr
        print('NATIVE_SDK_RANGES_IOTA_PASS')
if __name__=='__main__':
    main()
