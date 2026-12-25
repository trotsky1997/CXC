# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK common_reference reference_wrapper."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <functional>
#include <type_traits>
#if !defined(__cpp_lib_common_reference_wrapper) || __cpp_lib_common_reference_wrapper < 202302L
#error actual common_reference_wrapper SDK feature not enabled
#endif
using R=std::reference_wrapper<int>;
using C=std::reference_wrapper<const int>;
static_assert(std::is_same_v<std::common_reference_t<R,int&>,int&>);
static_assert(std::is_same_v<std::common_reference_t<int&,R>,int&>);
static_assert(std::is_same_v<std::common_reference_t<C,int&>,const int&>);
static_assert(std::is_same_v<std::common_reference_t<const int&,R>,const int&>);
static_assert(std::common_reference_with<R,int&>);
static_assert(!std::is_same_v<std::common_reference_t<C,int&>,int&>);
constexpr bool probe(int n){
    int x=n;
    R r=std::ref(x);
    std::common_reference_t<R,int&> y=r;
    y=n+2;
    C c=std::cref(x);
    std::common_reference_t<C,int&> z=c;
    return &z==&x && &y==&x && z==n+2;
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
        src=d/'common_reference_wrapper.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'common_reference_wrapper.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('const_write','void bad(){int x=1;C c=std::cref(x);std::common_reference_t<C,int&> z=c;z=2;}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('const' in r.stderr or 'modifiable' in r.stderr or 'read-only' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_COMMON_REFERENCE_WRAPPER_PASS')
if __name__=='__main__':
    main()
