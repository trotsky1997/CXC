# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK basic_const_iterator const projection and arithmetic."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <iterator>
#include <ranges>
#include <type_traits>
#if !defined(__cpp_lib_ranges_as_const) || __cpp_lib_ranges_as_const < 202207L
#error actual const iterator SDK feature not enabled
#endif
using I=std::basic_const_iterator<int*>;
static_assert(std::is_same_v<decltype(*std::declval<I&>()),const int&>);
static_assert(std::is_same_v<decltype(std::ranges::iter_move(std::declval<I&>())),const int&&>);
static_assert(std::random_access_iterator<I>);
static_assert(!std::indirectly_writable<I,int>);
constexpr bool probe(int n){
    int a[3]={n,n+1,n+2};
    I i(a),e(a+3);
    if(i.base()!=a || e-i!=3 || i[1]!=n+1 || *(i+2)!=n+2)return false;
    ++i;
    if(*i!=n+1 || i.base()!=a+1 || !(i<e))return false;
    a[1]=n+9;
    return *i==n+9 && &*i==a+1;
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
    if not (a.cxx_include/'iterator').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <iterator> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'basic_const_iterator.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'basic_const_iterator.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('write','void bad(){int a[1]={};I i(a);*i=2;}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('const' in r.stderr or 'modifiable' in r.stderr or 'read-only' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_BASIC_CONST_ITERATOR_PASS')
if __name__=='__main__':
    main()
