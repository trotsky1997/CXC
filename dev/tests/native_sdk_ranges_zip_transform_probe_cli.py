# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 zip_transform lazy callback instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <ranges>
#ifndef __cpp_lib_ranges_zip
#error actual ranges zip SDK feature not enabled
#endif
struct Trace{int calls=0;int left[4]={};long right[4]={};};
struct Add{
    Trace* t;
    constexpr long operator()(int a,long b)const{
        if(t->calls<4){t->left[t->calls]=a;t->right[t->calls]=b;}
        ++t->calls;return a+b;
    }
};
struct Bad{};
template<class F> concept CanTransform=requires(F f,int(&a)[3],long(&b)[2]){
    std::views::zip_transform(f,a,b);
};
static_assert(CanTransform<Add> && !CanTransform<Bad>);
"""
BODY="""
constexpr bool check(int n,long m){
    int a[3]={n,n+1,n+2};
    long b[2]={m,m+1};
    Trace t;
    auto v=std::views::zip_transform(Add{&t},a,b);
    if(t.calls!=0 || v.size()!=2)return false;
    auto i=v.begin();auto end=v.end();
    if(t.calls!=0 || i==end)return false;
    if(*i!=n+m || t.calls!=1 || t.left[0]!=n || t.right[0]!=m)return false;
    if(*i!=n+m || t.calls!=2 || t.left[1]!=n || t.right[1]!=m)return false;
    ++i;
    if(t.calls!=2 || i==end)return false;
    if(*i!=n+m+2 || t.calls!=3 || t.left[2]!=n+1 || t.right[2]!=m+1)return false;
    ++i;
    return i==end && t.calls==3;
}
static_assert(check(3,5L));
extern "C" int exercise(int n,long m){return check(n,m)?0:1;}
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
        src=d/'zip_transform_probe.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'zip_transform_probe.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int,long);\nint main(){return exercise(17,29)||exercise(-5,-13);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        bad=d/'bad.cpp'
        bad.write_text(PREFIX+'void bad(){int a[3]={};long b[2]={};(void)std::views::zip_transform(Bad{},a,b);}\n',encoding='ascii')
        r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
        assert r.returncode!=0 and 'no viable function for the call' in r.stderr,r.stderr
        print('NATIVE_SDK_RANGES_ZIP_TRANSFORM_PROBE_PASS')
if __name__=='__main__':
    main()
