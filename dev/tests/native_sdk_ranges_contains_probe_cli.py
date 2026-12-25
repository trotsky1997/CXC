# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK contains_subrange predicate instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <algorithm>
#include <ranges>
#if !defined(__cpp_lib_ranges_contains) || __cpp_lib_ranges_contains < 202207L
#error actual ranges contains SDK feature not enabled
#endif
struct Trace{int calls=0;int left[8]={};int right[8]={};};
struct Equal{
    Trace* t;
    constexpr bool operator()(int x,int y)const{
        if(t->calls<8){t->left[t->calls]=x;t->right[t->calls]=y;}
        ++t->calls;
        return x==y;
    }
};
struct Bad{void operator()()const{}};
template<class P> concept CanContain=requires(int(&a)[4],int(&b)[2],P p){std::ranges::contains_subrange(a,b,p);};
static_assert(CanContain<Equal> && !CanContain<Bad>);
"""
BODY="""
constexpr bool check(int n){
    int a[4]={n,n+1,n,n+2};
    int b[2]={n,n+2};
    int no[2]={n,n+3};
    Trace t;
    if(!std::ranges::contains_subrange(a,b,Equal{&t}) || t.calls!=5)return false;
    int expected_left[5]={n,n+1,n+1,n,n+2};
    int expected_right[5]={n,n+2,n,n,n+2};
    for(int i=0;i<5;++i)if(t.left[i]!=expected_left[i] || t.right[i]!=expected_right[i])return false;
    t=Trace{};
    if(std::ranges::contains_subrange(a,no,Equal{&t}) || t.calls==0 || t.calls>8)return false;
    t=Trace{};
    auto empty=std::ranges::subrange(b,b);
    return std::ranges::contains_subrange(a,empty,Equal{&t}) && t.calls==0;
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
        src=d/'ranges_contains_probe.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'ranges_contains_probe.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('bad_projection','std::ranges::contains_subrange(a,b,Bad{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int a[2]={1,2};int b[1]={1};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'no matching constructor' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_RANGES_CONTAINS_PROBE_PASS')
if __name__=='__main__':
    main()
