# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK bounded and unbounded repeat with finite traversal."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#if !defined(__cpp_lib_ranges_repeat) || __cpp_lib_ranges_repeat < 202207L
#error actual ranges repeat SDK feature not enabled
#endif
using V=decltype(std::views::repeat(3,4));
using U=decltype(std::views::repeat(3));
template<class B> concept CanRepeatBound=requires(B b){std::views::repeat(3,b);};
"""
BODY="""
static_assert(std::ranges::sized_range<V>);
static_assert(std::ranges::random_access_range<V>);
static_assert(!std::ranges::sized_range<U>);
static_assert(__is_same(std::ranges::range_reference_t<V>,const int&));
static_assert(CanRepeatBound<int> && !CanRepeatBound<double>);
constexpr bool check(int n){
    auto v=std::views::repeat(n,4);
    if(v.size()!=4 || v[3]!=n) return false;
    int count=0;
    for(int x:v){if(x!=n) return false; ++count;}
    if(count!=4) return false;
    auto infinite=std::views::repeat(n+1);
    auto bounded=infinite | std::views::take(3);
    count=0;
    for(int x:bounded){if(x!=n+1) return false; ++count;}
    if(count!=3) return false;
    auto empty=std::views::repeat(n,0);
    auto clamped=v | std::views::take(9);
    auto tail=v | std::views::drop(2);
    return empty.size()==0 && empty.begin()==empty.end() &&
        clamped.size()==4 && tail.size()==2 && *tail.begin()==n;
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
        src=d/'repeat.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'repeat.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('bound','std::views::repeat(n,2.0)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_RANGES_REPEAT_PASS')
if __name__=='__main__':
    main()
