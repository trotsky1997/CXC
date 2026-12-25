# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK find_last forward-only iterator and borrowed result."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <algorithm>
#include <ranges>
#include <forward_list>
#include <iterator>
#include <type_traits>
#if !defined(__cpp_lib_ranges_find_last) || __cpp_lib_ranges_find_last < 202207L
#error actual ranges find_last SDK feature not enabled
#endif
using F=std::forward_list<int>;
using I=std::istream_iterator<int>;
template<class T> concept CanFind=requires(T a){std::ranges::find_last(a,a,1);};
static_assert(CanFind<F::iterator>);
static_assert(!CanFind<I>);
static_assert(std::is_same_v<decltype(std::ranges::find_last(std::declval<F>(),1)),std::ranges::dangling>);
"""
BODY="""
extern "C" int exercise(int n){
    F f={n,n+1,n,n+2,n+3};
    auto r=std::ranges::find_last(f,n);
    if(r.empty() || *r.begin()!=n || r.end()!=f.end())return 1;
    auto k=r.begin();++k;
    if(*k!=n+2)return 2;
    ++k;
    if(*k!=n+3 || ++k!=r.end())return 3;
    *r.begin()=n+9;
    auto j=f.begin();++j;++j;
    if(*j!=n+9)return 4;
    auto missing=std::ranges::find_last(f,n+7);
    return missing.empty() && missing.begin()==f.end()?0:5;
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
    if not (a.cxx_include/'algorithm').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <algorithm> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'ranges_find_last_forward.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'ranges_find_last_forward.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('input_only','std::ranges::find_last(I{},I{},1)')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+'void bad(){int a[2]={1,2};(void)'+op+';}\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable function for the call' in r.stderr or 'no matching constructor' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_RANGES_FIND_LAST_FORWARD_PASS')
if __name__=='__main__':
    main()
