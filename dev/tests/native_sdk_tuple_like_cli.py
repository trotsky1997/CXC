# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK tuple-like conversion and assignment."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <tuple>
#include <array>
#include <type_traits>
#if !defined(__cpp_lib_tuple_like) || __cpp_lib_tuple_like < 202207L
#error actual tuple_like SDK feature not enabled
#endif
using A=std::array<int,2>;
using T=std::tuple<int,long>;
static_assert(std::is_constructible_v<T,A&>);
static_assert(std::is_assignable_v<T&,A&>);
static_assert(!std::is_constructible_v<T,std::array<int,3>&>);
constexpr bool probe(int n){
    A a{n,n+1};
    T t(a);
    if(std::get<0>(t)!=n || std::get<1>(t)!=n+1)return false;
    a[0]=n+2;
    a[1]=n+3;
    if(std::get<0>(t)!=n || std::get<1>(t)!=n+1)return false;
    t=a;
    if(std::get<0>(t)!=n+2 || std::get<1>(t)!=n+3)return false;
    auto z=std::tuple_cat(a,std::pair<int,int>{n+4,n+5});
    return std::get<0>(z)==n+2 && std::get<1>(z)==n+3 && std::get<2>(z)==n+4 && std::get<3>(z)==n+5;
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
        src=d/'tuple_like.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'tuple_like.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('wrong_arity','void bad(){std::array<int,3> a{};T t(a);}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no matching constructor' in r.stderr or 'no viable' in r.stderr or 'constraints' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_TUPLE_LIKE_PASS')
if __name__=='__main__':
    main()
