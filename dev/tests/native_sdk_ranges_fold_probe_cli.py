# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK fold algorithms operation instrumentation."""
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
struct Trace{
    int calls=0;
    int values[3]={};
    long accum[3]={};
};
struct Append{
    Trace* t;
    constexpr long operator()(long a,int b)const{
        if(t->calls<3){t->values[t->calls]=b;t->accum[t->calls]=a;}
        ++t->calls;
        return 10*a+b;
    }
};
struct Prepend{
    Trace* t;
    constexpr long operator()(int a,long b)const{
        if(t->calls<3){t->values[t->calls]=a;t->accum[t->calls]=b;}
        ++t->calls;
        return a+10*b;
    }
};
struct Bad{void operator()(int)const{}};
template<class F> concept CanFold=requires(int(&a)[3],F f){std::ranges::fold_left(a,0L,f);};
static_assert(CanFold<Append> && !CanFold<Bad>);
"""
BODY="""
constexpr bool check(int n){
    int d=n&7;
    int a[3]={d,2,3};
    Trace t;
    auto l=std::ranges::fold_left(a,1L,Append{&t});
    if(l!=1000+100*d+23 || t.calls!=3 || t.values[0]!=d || t.values[1]!=2 || t.values[2]!=3 ||
        t.accum[0]!=1 || t.accum[1]!=10+d || t.accum[2]!=100+10*d+2)return false;
    t=Trace{};
    auto r=std::ranges::fold_right(a,1L,Prepend{&t});
    if(r!=1320+d || t.calls!=3 || t.values[0]!=3 || t.values[1]!=2 || t.values[2]!=d ||
        t.accum[0]!=1 || t.accum[1]!=13 || t.accum[2]!=132)return false;
    t=Trace{};
    auto f=std::ranges::fold_left_first(a,Append{&t});
    if(!f || *f!=100*d+23 || t.calls!=2 || t.values[0]!=2 || t.values[1]!=3 ||
        t.accum[0]!=d || t.accum[1]!=10*d+2)return false;
    t=Trace{};
    auto empty=std::ranges::subrange(a,a);
    return std::ranges::fold_left(empty,7L,Append{&t})==7 && !std::ranges::fold_left_first(empty,Append{&t}) && t.calls==0;
}
static_assert(check(4));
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
        src=d/'ranges_fold_probe.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'ranges_fold_probe.o'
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
        print('NATIVE_SDK_RANGES_FOLD_PROBE_PASS')
if __name__=='__main__':
    main()
