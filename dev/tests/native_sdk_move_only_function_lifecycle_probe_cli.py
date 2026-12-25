# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK move_only_function lifecycle instrumentation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <functional>
#include <type_traits>
#if !defined(__cpp_lib_move_only_function) || __cpp_lib_move_only_function < 202110L
#error actual move_only_function SDK feature not enabled
#endif
struct Trace{
    int constructed=0,moves=0,destroyed=0,live=0,calls=0;
    int results[4]={};
};
struct F{
    Trace* t;
    int n;
    F(Trace& state,int value):t(&state),n(value){++t->constructed;++t->live;}
    F(const F&)=delete;
    F(F&& f)noexcept:t(f.t),n(f.n){++t->constructed;++t->moves;++t->live;}
    ~F(){++t->destroyed;--t->live;}
    int operator()(int delta){
        n+=delta;
        if(t->calls<4)t->results[t->calls]=n;
        ++t->calls;return n;
    }
};
using M=std::move_only_function<int(int)>;
struct Bad{void operator()(){}};
static_assert(std::is_constructible_v<M,F>);
static_assert(!std::is_constructible_v<M,Bad>);
"""
BODY="""
extern "C" int exercise(int n){
    Trace t;
    {
        M a=F(t,n);
        if(!a || t.live!=1 || t.constructed!=t.destroyed+1 || t.moves<1)return 1;
        if(a(2)!=n+2 || t.calls!=1)return 2;
        M b(std::move(a));
        if(!b || t.live!=1 || t.constructed!=t.destroyed+1)return 3;
        if(b(3)!=n+5 || t.calls!=2)return 4;
        b=nullptr;
        if(b || t.live!=0 || t.constructed!=t.destroyed)return 5;
        M c=F(t,n+10);
        if(c(1)!=n+11 || t.calls!=3 || t.live!=1)return 6;
    }
    return t.live==0 && t.constructed==t.destroyed && t.calls==3 &&
           t.results[0]==n+2 && t.results[1]==n+5 && t.results[2]==n+11?0:7;
}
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
        src=d/'move_only_function_lifecycle_probe.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'move_only_function_lifecycle_probe.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('bad_callable','M(Bad{})'),('move_only_lvalue','M(f)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){Trace t;F f(t,3);(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'no matching constructor' in r.stderr or 'deleted' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_MOVE_ONLY_FUNCTION_LIFECYCLE_PROBE_PASS')
if __name__=='__main__':
    main()
