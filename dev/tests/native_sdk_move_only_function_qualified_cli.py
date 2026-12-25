# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK move_only_function cv/ref and noexcept qualification."""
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
using F=std::move_only_function<int(int)&& noexcept>;
using C=std::move_only_function<int(int) const& noexcept>;
struct RV{
    int n;
    explicit RV(int v):n(v){}
    RV(const RV&)=delete;
    RV(RV&&)=default;
    int operator()(int x)&& noexcept{return n+x;}
};
struct Const{
    int n;
    int operator()(int x)const& noexcept{return n+x;}
};
struct Throwing{int operator()(int x)&&{return x;}};
struct LValue{int operator()(int x)& noexcept{return x;}};
static_assert(std::is_invocable_v<F&&,int>);
static_assert(!std::is_invocable_v<F&,int>);
static_assert(std::is_nothrow_invocable_v<F&&,int>);
static_assert(!std::is_constructible_v<F,Throwing>);
static_assert(!std::is_constructible_v<F,LValue>);
static_assert(std::is_nothrow_invocable_v<const C&,int>);
"""
BODY="""
extern "C" int exercise(int n){
    F f=RV(n);
    if(!f || static_cast<F&&>(f)(3)!=n+3)return 1;
    const C c=Const{n};
    return c && c(4)==n+4?0:2;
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
        src=d/'move_only_function_qualified.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'move_only_function_qualified.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('throwing','F(Throwing{})'),('lvalue_target','F(LValue{})')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int n=3;(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'no matching constructor' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_MOVE_ONLY_FUNCTION_QUALIFIED_PASS')
if __name__=='__main__':
    main()
