# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK composed filter/transform adaptor closure."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#ifndef __cpp_lib_ranges
#error actual ranges SDK feature not enabled
#endif
struct Even {constexpr bool operator()(int n)const noexcept{return n%2==0;}};
struct Twice {constexpr long operator()(int n)const noexcept{return n*2L;}};
struct Bad {};
using V=decltype(std::declval<int(&)[4]>() | std::views::filter(Even{}) | std::views::transform(Twice{}));
template<class F> concept CanFilter=requires(F f,int(&a)[4]){std::views::filter(a,f);};
template<class F> concept CanTransform=requires(F f,int(&a)[4]){std::views::transform(a,f);};
"""
BODY="""
static_assert(std::ranges::bidirectional_range<V>);
static_assert(!std::ranges::random_access_range<V>);
static_assert(!std::ranges::sized_range<V>);
static_assert(__is_same(std::ranges::range_reference_t<V>,long));
static_assert(CanFilter<Even> && !CanFilter<Bad>);
static_assert(CanTransform<Twice> && !CanTransform<Bad>);
constexpr bool check(int n){
    int a[4]={n*2+1,n*2+2,n*2+3,n*2+4};
    auto adaptor=std::views::filter(Even{}) | std::views::transform(Twice{});
    auto v=a | adaptor;
    long sum=0;
    int count=0;
    for(long x:v){sum+=x;++count;}
    if(count!=2 || sum!=8L*n+12) return false;
    auto i=v.begin();
    if(i==v.end() || *i!=4L*n+4) return false;
    auto j=v.end();
    --j;
    return *j==4L*n+8 && a[0]==n*2+1;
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
        src=d/'pipeline.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'pipeline.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,operation in [('filter','std::views::filter(a,Bad{})'),
                               ('transform','std::views::transform(a,Bad{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int a[4]={};(void)'+operation+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0,(name,r.stderr)
        print('NATIVE_SDK_RANGES_FILTER_TRANSFORM_PASS')
if __name__=='__main__':
    main()
