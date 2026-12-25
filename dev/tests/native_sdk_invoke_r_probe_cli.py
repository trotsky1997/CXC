# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK invoke_r conversion and void discard instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <functional>
#include <type_traits>
#if !defined(__cpp_lib_invoke_r) || __cpp_lib_invoke_r < 202106L
#error actual invoke_r SDK feature not enabled
#endif

struct Trace {int calls=0;int converts=0;int steps=0;int kind[3]={};};
struct Result {
    Trace* t;
    int n;
    constexpr operator long() const noexcept {
        ++t->converts;
        if(t->steps<3)t->kind[t->steps]=2;
        ++t->steps;
        return n;
    }
};
struct F {
    Trace* t;
    constexpr Result operator()(int x) noexcept {
        ++t->calls;
        if(t->steps<3)t->kind[t->steps]=1;
        ++t->steps;
        return Result{t,x+2};
    }
};
struct NotConvertible {};
template<class R> concept CanInvoke=requires(F& f){std::invoke_r<R>(f,1);};
static_assert(CanInvoke<long>);
static_assert(CanInvoke<void>);
static_assert(!CanInvoke<NotConvertible>);
static_assert(std::is_same_v<decltype(std::invoke_r<long>(std::declval<F&>(),1)),long>);
static_assert(noexcept(std::invoke_r<long>(std::declval<F&>(),1)));
constexpr bool probe(int n){
    Trace t;
    F f{&t};
    auto a=std::invoke_r<long>(f,n);
    if(a!=n+2 || t.calls!=1 || t.converts!=1 || t.steps!=2 ||
       t.kind[0]!=1 || t.kind[1]!=2)return false;
    std::invoke_r<void>(f,n);
    return t.calls==2 && t.converts==1 && t.steps==3 && t.kind[2]==1;
}
static_assert(probe(13));
"""
BODY="""
extern "C" int exercise(int n){return probe(n)?0:1;}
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
    if not (a.cxx_include/'functional').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <functional> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'invoke_r.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'invoke_r.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('nonconvertible','std::invoke_r<NotConvertible>(f,1)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){Trace t;F f{&t};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable' in r.stderr or 'constraints' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_INVOKE_R_PROBE_PASS')
if __name__=='__main__':
    main()
