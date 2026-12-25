# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK is_scoped_enum distinction."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <type_traits>
#if !defined(__cpp_lib_is_scoped_enum) || __cpp_lib_is_scoped_enum < 202011L
#error actual is_scoped_enum SDK feature not enabled
#endif
enum class Scoped : unsigned {one=1};
enum Plain : unsigned {plain=1};
enum struct Opaque : int;
struct Class {};
static_assert(std::is_scoped_enum_v<Scoped>);
static_assert(std::is_scoped_enum<const Scoped>::value);
static_assert(std::is_scoped_enum_v<const volatile Opaque>);
static_assert(!std::is_scoped_enum_v<Plain>);
static_assert(!std::is_scoped_enum_v<int>);
static_assert(!std::is_scoped_enum_v<Class>);
static_assert(!std::is_scoped_enum_v<Scoped&>);
static_assert(!std::is_scoped_enum_v<Scoped*>);
constexpr int probe(int n){
    return std::is_scoped_enum_v<Scoped>?n+1:n-1;
}
static_assert(probe(13)==14);
"""
BODY="""
extern "C" int exercise(int n){return probe(n)==n+1?0:1;}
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
        src=d/'is_scoped_enum.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'is_scoped_enum.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('unscoped','static_assert(std::is_scoped_enum_v<Plain>);')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('static assertion' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_IS_SCOPED_ENUM_PASS')
if __name__=='__main__':
    main()
