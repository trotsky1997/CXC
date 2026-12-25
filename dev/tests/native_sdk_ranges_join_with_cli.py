# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK bounded join_with separators and empty inner ranges."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#include <span>
#if !defined(__cpp_lib_ranges_join_with) || __cpp_lib_ranges_join_with < 202202L
#error actual ranges join_with SDK feature not enabled
#endif
using V=decltype(std::declval<int(&)[2][2]>() | std::views::join_with(9));
template<class T> concept CanJoin=requires(T& x){std::views::join_with(x,9);};
"""
BODY="""
static_assert(std::ranges::bidirectional_range<V>);
static_assert(__is_same(std::ranges::range_reference_t<V>,int&));
static_assert(CanJoin<int[2][2]> && !CanJoin<int>);
constexpr bool check(int n){
    int a[2][2]={{n,n+1},{n+2,n+3}};
    auto v=a | std::views::join_with(9);
    int expected[5]={n,n+1,9,n+2,n+3};
    int i=0;
    for(int x:v){if(i>=5||x!=expected[i]) return false;++i;}
    if(i!=5) return false;
    *v.begin()=n+10;
    if(a[0][0]!=n+10) return false;
    int del[2]={7,8};
    auto multi=std::views::join_with(a,del);
    int exp2[6]={n+10,n+1,7,8,n+2,n+3};
    i=0;
    for(int x:multi){if(i>=6||x!=exp2[i]) return false;++i;}
    if(i!=6) return false;
    auto empty_outer=a | std::views::take(0) | std::views::join_with(9);
    auto no_del=a | std::views::join_with(std::span<int>{});
    i=0;
    for(int x:no_del){if(i>=4) return false;++i;}
    if(i!=4 || empty_outer.begin()!=empty_outer.end()) return false;
    std::span<int> rows[3]={std::span<int>(a[0]),std::span<int>{},std::span<int>(a[1])};
    auto empty_inner=rows | std::views::join_with(9);
    int exp3[6]={n+10,n+1,9,9,n+2,n+3};
    i=0;
    for(int x:empty_inner){if(i>=6||x!=exp3[i]) return false;++i;}
    return i==6;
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
        src=d/'join_with.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'join_with.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('join','std::views::join_with(n,9)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_RANGES_JOIN_WITH_PASS')
if __name__=='__main__':
    main()
