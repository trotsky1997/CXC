# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK mdspan-style ordinary consteval predicate constraint."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <array>
#include <span>
consteval bool all_dynamic(std::span<const int> a){
    for(int x:a)if(x!=-1)return false;
    return true;
}
template<std::array A> struct X{static constexpr int v=0;};
template<std::array A> requires (all_dynamic(A)) struct X<A>{static constexpr int v=1;};
static_assert(X<std::array<int,2>{-1,-1}>::v==1);
static_assert(X<std::array<int,2>{-1,2}>::v==0);
"""
BODY="""
extern "C" int exercise(int n){return n?X<std::array<int,2>{-1,-1}>::v!=1:X<std::array<int,2>{-1,2}>::v!=0;}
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
    if not (a.cxx_include/'span').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <span> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'mdspan_consteval_predicate.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'mdspan_consteval_predicate.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('malformed_call','template<std::array A> requires (all_dynamic<A>()) struct Y{};')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('syntax error' in r.stderr or 'template' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_MDSPAN_CONSTEVAL_PREDICATE_PASS')
if __name__=='__main__':
    main()
