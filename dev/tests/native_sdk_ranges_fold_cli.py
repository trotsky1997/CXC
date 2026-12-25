# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK fold algorithms, order and empty ranges."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <algorithm>
#include <ranges>
#if !defined(__cpp_lib_ranges_fold) || __cpp_lib_ranges_fold < 202207L
#error actual ranges fold SDK feature not enabled
#endif
struct Append {constexpr long operator()(long a,int b)const{return 10*a+b;}};
struct Prepend {constexpr long operator()(int a,long b)const{return a+10*b;}};
struct Bad {void operator()(int)const{}};
template<class F> concept CanFold=requires(int(&a)[3],F f){std::ranges::fold_left(a,0L,f);};
"""
BODY="""
static_assert(CanFold<Append> && !CanFold<Bad>);
constexpr bool check(int d){
    int a[3]={d,2,3};
    auto left=std::ranges::fold_left(a,1L,Append{});
    auto right=std::ranges::fold_right(a,1L,Prepend{});
    static_assert(__is_same(decltype(left),long));
    if(left!=1000+100*d+23 || right!=1320+d) return false;
    auto first=std::ranges::fold_left_first(a,Append{});
    auto last=std::ranges::fold_right_last(a,Prepend{});
    if(!first || *first!=100*d+23 || !last || *last!=320+d) return false;
    auto none=a | std::views::take(0);
    if(std::ranges::fold_left(none,7L,Append{})!=7 ||
        std::ranges::fold_right(none,8L,Prepend{})!=8) return false;
    return !std::ranges::fold_left_first(none,Append{}) &&
           !std::ranges::fold_right_last(none,Prepend{});
}
static_assert(check(4));
extern "C" int exercise(int n){return check(n&7)?0:1;}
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
        src=d/'ranges_fold.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'ranges_fold.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('bad_callable','std::ranges::fold_left(a,0L,Bad{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int a[2]={1,2};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'no matching constructor' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_RANGES_FOLD_PASS')
if __name__=='__main__':
    main()
