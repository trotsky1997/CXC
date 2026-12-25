# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK starts_with and ends_with instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <algorithm>
#include <ranges>
#if !defined(__cpp_lib_ranges_starts_ends_with) || __cpp_lib_ranges_starts_ends_with < 202106L
#error actual ranges starts_ends_with SDK feature not enabled
#endif
struct Trace{
    int n=0;
    int left[4]={};
    int right[4]={};
};
struct Equal{
    Trace* trace;
    constexpr bool operator()(int a,int b)const{
        if(trace->n<4){trace->left[trace->n]=a;trace->right[trace->n]=b;}
        ++trace->n;
        return a==b;
    }
};
struct Bad{void operator()()const{}};
template<class P> concept CanStart=requires(int(&a)[3],int(&b)[2],P p){std::ranges::starts_with(a,b,p);};
static_assert(CanStart<Equal> && !CanStart<Bad>);
"""
BODY="""
constexpr bool check(int n){
    int a[4]={n,n+1,n+2,n+3};
    int head[2]={n,n+1};
    int bad[3]={n,n+9,n+2};
    int tail[2]={n+2,n+3};
    Trace t;
    if(!std::ranges::starts_with(a,head,Equal{&t}) || t.n!=2 ||
        t.left[0]!=n || t.left[1]!=n+1 || t.right[0]!=n || t.right[1]!=n+1)return false;
    t=Trace{};
    if(std::ranges::starts_with(a,bad,Equal{&t}) || t.n!=2 ||
        t.left[0]!=n || t.left[1]!=n+1 || t.right[0]!=n || t.right[1]!=n+9)return false;
    t=Trace{};
    auto empty=std::ranges::subrange(head,head);
    if(!std::ranges::starts_with(a,empty,Equal{&t}) || t.n!=0)return false;
    if(!std::ranges::ends_with(a,tail,Equal{&t}) || t.n!=2 ||
       t.left[0]!=n+2 || t.left[1]!=n+3 || t.right[0]!=n+2 || t.right[1]!=n+3)return false;
    return true;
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
        src=d/'ranges_starts_ends_probe.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'ranges_starts_ends_probe.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('bad_start','std::ranges::starts_with(a,b,Bad{})'),('bad_end','std::ranges::ends_with(a,b,Bad{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int a[2]={1,2};int b[1]={1};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'no matching constructor' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_RANGES_STARTS_ENDS_PROBE_PASS')
if __name__=='__main__':
    main()
