# SPDX-License-Identifier: Apache-2.0
"""Actual packaged SDK bounded chunk_by predicate groups, bidirectional iteration and references."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#if !defined(__cpp_lib_ranges_chunk_by) || __cpp_lib_ranges_chunk_by < 202202L
#error actual ranges chunk_by SDK feature not enabled
#endif
struct Nondecreasing {
    constexpr bool operator()(int a,int b) const { return a<=b; }
};
struct Bad { constexpr bool operator()(int) const {return true;} };
using V=decltype(std::declval<int(&)[5]>() | std::views::chunk_by(Nondecreasing{}));
template<class T,class P> concept CanChunkBy=requires(T& x,P p){std::views::chunk_by(x,p);};
"""
BODY="""
static_assert(std::ranges::bidirectional_range<V>);
static_assert(!std::ranges::sized_range<V>);
static_assert(CanChunkBy<int[5],Nondecreasing> && !CanChunkBy<int[5],Bad>);
static_assert(!CanChunkBy<int,Nondecreasing>);
constexpr bool check(int n){
    int a[5]={n,n+1,n+1,n-1,n+2};
    auto v=a | std::views::chunk_by(Nondecreasing{});
    int group=0,count=0;
    for(auto part:v){
        if((group==0 && part.size()!=3) || (group==1 && part.size()!=2) || group>=2) return false;
        for(int x:part){if(x!=a[count]) return false;++count;}
        ++group;
    }
    if(group!=2 || count!=5) return false;
    auto last=v.end(); --last;
    auto part=*last;
    if(part.size()!=2 || *part.begin()!=n-1) return false;
    auto first=*v.begin();
    // Mutate a reference without invalidating any existing group boundary.
    *first.begin()=n-2;
    auto empty=a | std::views::take(0) | std::views::chunk_by(Nondecreasing{});
    int one[1]={n};
    auto single=one | std::views::chunk_by(Nondecreasing{});
    return a[0]==n-2 && empty.begin()==empty.end() &&
        (*single.begin()).size()==1 && *(*single.begin()).begin()==n;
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
        src=d/'chunk_by.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'chunk_by.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('range','std::views::chunk_by(n,Nondecreasing{})'),('predicate','std::views::chunk_by(a,Bad{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;int a[4]={0,1,2,3};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and 'no viable function for the call' in r.stderr,(name,r.stderr)
        print('NATIVE_SDK_RANGES_CHUNK_BY_PASS')
if __name__=='__main__':
    main()
