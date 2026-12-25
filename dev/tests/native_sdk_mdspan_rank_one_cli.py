# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK mdspan rank one indexing and aliasing."""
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
using E=std::extents<int,std::dynamic_extent>;
using M=std::mdspan<int,E>;
using C=std::mdspan<const int,E>;
static_assert(M::rank()==1 && M::rank_dynamic()==1);
static_assert(!std::is_constructible_v<M,const int*,int>);
constexpr bool probe(int n){
    int a[3]={n,n+1,n+2};
    M v(a,3);
    C c(v);
    if(v.size()!=3 || v.extent(0)!=3 || v.data_handle()!=a || v[1]!=n+1)return false;
    v[1]=n+9;
    return &v[1]==a+1 && c[1]==n+9 && a[1]==n+9 && v.mapping().required_span_size()==3;
}
static_assert(probe(7));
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
    if not (a.cxx_include/'mdspan').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <mdspan> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'mdspan_rank_one.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'mdspan_rank_one.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('const_data','void bad(){const int a[3]={};M v(a,3);}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no matching constructor' in r.stderr or 'no viable' in r.stderr or 'constraints' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_MDSPAN_RANK_ONE_PASS')
if __name__=='__main__':
    main()
