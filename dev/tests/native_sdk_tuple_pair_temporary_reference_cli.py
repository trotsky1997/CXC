# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK tuple/pair temporary-reference rejection."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <tuple>
#include <utility>
#include <type_traits>
#if !defined(__cpp_lib_reference_from_temporary) || __cpp_lib_reference_from_temporary < 202202L
#error actual reference_from_temporary SDK feature not enabled
#endif
using P=std::pair<const int&,int>;
using T=std::tuple<const int&>;
using W=std::tuple<const long&>;
using Q=std::pair<const long&,int>;
static_assert(std::is_constructible_v<P,int&,int>);
static_assert(std::is_constructible_v<T,int&>);
static_assert(!std::is_constructible_v<W,int&>);
static_assert(!std::is_constructible_v<Q,int&,int>);
constexpr bool probe(int n){
    int x=n;
    P p(x,n+1);
    T t(x);
    x=n+2;
    return &p.first==&x && &std::get<0>(t)==&x && p.first==n+2 && std::get<0>(t)==n+2 && p.second==n+1;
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
    if not (a.cxx_include/'tuple').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <tuple> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'tuple_pair_temporary_reference.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'tuple_pair_temporary_reference.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('conversion_temporary','void bad(){int n=1;W t(n);}'),('pair_conversion_temporary','void bad(){int n=1;Q q(n,2);}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('deleted' in r.stderr or 'no matching constructor' in r.stderr or 'no viable' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_TUPLE_PAIR_TEMPORARY_REFERENCE_PASS')
if __name__=='__main__':
    main()
