# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK mdspan extents/layout mapping."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <mdspan>
#include <type_traits>
#if !defined(__cpp_lib_mdspan) || __cpp_lib_mdspan < 202207L
#error actual mdspan SDK feature not enabled
#endif
using E=std::extents<int,2,std::dynamic_extent>;
static_assert(E::rank()==2 && E::rank_dynamic()==1 && E::static_extent(0)==2);
static_assert(!std::is_constructible_v<E,int,int,int>);
constexpr bool probe(int n){
    E e(n);
    std::layout_right::mapping<E> r(e);
    std::layout_left::mapping<E> l(e);
    return e.extent(0)==2 && e.extent(1)==n && r.required_span_size()==2*n && l.required_span_size()==2*n
        && r(1,1)==n+1 && l(1,1)==3 && r.stride(0)==n && r.stride(1)==1 && l.stride(0)==1 && l.stride(1)==2
        && r.is_unique() && r.is_exhaustive() && l.is_unique() && l.is_exhaustive();
}
static_assert(probe(5));
"""
BODY="""
extern "C" int exercise(int n){return probe(2+(n&3))?0:1;}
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
    if not (a.cxx_include/'mdspan').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <mdspan> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'mdspan_mapping.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'mdspan_mapping.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('wrong_rank','void bad(){E e(2,3,4);}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no matching constructor' in r.stderr or 'no viable' in r.stderr or 'constraints' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_MDSPAN_MAPPING_PASS')
if __name__=='__main__':
    main()
