# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK reference_from_temporary public traits."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <type_traits>
#if !defined(__cpp_lib_reference_from_temporary) || __cpp_lib_reference_from_temporary < 202202L
#error actual reference_from_temporary SDK feature not enabled
#endif
struct Exp{explicit operator int()const{return 1;}};
struct S{};
static_assert(std::reference_constructs_from_temporary_v<const int&,int>);
static_assert(!std::reference_constructs_from_temporary_v<const int&,int&>);
static_assert(!std::reference_constructs_from_temporary_v<const int&,int&&>);
static_assert(std::reference_converts_from_temporary_v<const long&,int&>);
static_assert(!std::reference_converts_from_temporary_v<int&,int>);
static_assert(!std::reference_constructs_from_temporary_v<int,int>);
static_assert(std::reference_constructs_from_temporary_v<const S&,S>);
static_assert(!std::reference_converts_from_temporary_v<const S&,S&>);
static_assert(std::reference_constructs_from_temporary_v<const int&,Exp>);
static_assert(!std::reference_converts_from_temporary_v<const int&,Exp>);
constexpr bool probe(){return std::reference_constructs_from_temporary<const int&,int>::value &&
                               !std::reference_converts_from_temporary<const int&,int&>::value;}
static_assert(probe());
"""
BODY="""
extern "C" int exercise(int n){return probe() && (n==n)?0:1;}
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
    if not (a.cxx_include/'type_traits').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <type_traits> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'temporary_reference_traits.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'temporary_reference_traits.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('false_trait','static_assert(std::reference_constructs_from_temporary_v<const int&,int&>);')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('static assertion' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_TEMPORARY_REFERENCE_TRAITS_PASS')
if __name__=='__main__':
    main()
