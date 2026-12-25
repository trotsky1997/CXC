# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK bounded adjacent_transform callable value/reference results and lazy mutation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#if !defined(__cpp_lib_ranges_zip) || __cpp_lib_ranges_zip < 202110L
#error actual ranges adjacent transform SDK feature not enabled
#endif
struct Diff {
    constexpr long operator()(int a,int b) const { return long(b)-a; }
};
struct Bad { constexpr void operator()(int) const {} };
using V=decltype(std::declval<int(&)[4]>() | std::views::adjacent_transform<2>(Diff{}));
template<class T,class F> concept CanAdjacentTransform=requires(T& x,F f){std::views::adjacent_transform<2>(x,f);};
"""
BODY="""
static_assert(std::ranges::sized_range<V>);
static_assert(std::ranges::random_access_range<V>);
static_assert(__is_same(std::ranges::range_reference_t<V>,long));
static_assert(CanAdjacentTransform<int[4],Diff> && !CanAdjacentTransform<int[4],Bad>);
static_assert(!CanAdjacentTransform<int,Diff>);
constexpr bool check(int n){
    int a[4]={n,n+1,n+3,n+6};
    auto v=a | std::views::adjacent_transform<2>(Diff{});
    if(v.size()!=3) return false;
    int i=1;
    for(long x:v){
        if(x!=i) return false;
        ++i;
    }
    if(i!=4) return false;
    a[1]=n+10;
    if(*v.begin()!=10 || v[1]!=-7) return false;
    auto empty=a | std::views::take(0) | std::views::adjacent_transform<2>(Diff{});
    auto ref=a | std::views::adjacent_transform<2>([](int& x,int&)->int&{return x;});
    static_assert(__is_same(std::ranges::range_reference_t<decltype(ref)>,int&));
    *ref.begin()=n+8;
    return a[0]==n+8 && *v.begin()==2 && empty.size()==0 && empty.begin()==empty.end();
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
        src=d/'adjacent_transform.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'adjacent_transform.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('range','std::views::adjacent_transform<2>(n,Diff{})'),('callable','std::views::adjacent_transform<2>(a,Bad{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;int a[4]={0,1,2,3};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_RANGES_ADJACENT_TRANSFORM_PASS')
if __name__=='__main__':
    main()
