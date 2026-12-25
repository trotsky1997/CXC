# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK bind_back argument ordering and decay."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <functional>
#include <type_traits>
#if !defined(__cpp_lib_bind_back) || __cpp_lib_bind_back < 202202L
#error actual bind_back SDK feature not enabled
#endif
struct F {
    constexpr int operator()(int a,int b,int c) const{return 100*a+10*b+c;}
};
using B=decltype(std::bind_back(F{},2,3));
static_assert(std::is_invocable_v<B&,int>);
static_assert(!std::is_invocable_v<B&>);
static_assert(!std::is_invocable_v<B&,int,int>);
constexpr bool probe(int n){
    int b=2;
    auto x=std::bind_back(F{},b,3);
    b=8;
    if(x(n)!=100*n+23)return false;
    auto y=std::bind_back(F{},std::ref(b),3);
    if(y(n)!=100*n+83)return false;
    b=4;
    return y(n)==100*n+43 && x(n)==100*n+23;
}
static_assert(probe(1));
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
        src=d/'bind_back.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'bind_back.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('wrong_arity','f()')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){auto f=std::bind_back(F{},2,3);(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable' in r.stderr or 'constraints' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_BIND_BACK_PASS')
if __name__=='__main__':
    main()
