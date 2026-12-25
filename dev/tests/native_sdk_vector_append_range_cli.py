# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK vector append_range."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <vector>
#if !defined(__cpp_lib_containers_ranges) || __cpp_lib_containers_ranges < 202202L
#error actual containers_ranges SDK feature not enabled
#endif
struct Invalid {};
template<class R> concept CanAppend=requires(std::vector<int>& v,R& r){v.append_range(r);};
static_assert(CanAppend<int[2]>);
static_assert(!CanAppend<Invalid[2]>);
constexpr bool probe(int n){
    std::vector<int> v;
    v.reserve(4);
    if(v.capacity()!=4)return false;
    int a[2]={n,n+1};
    int b[3]={n+2,n+3,n+4};
    v.append_range(a);
    if(v.size()!=2 || v[0]!=n || v[1]!=n+1)return false;
    v.append_range(b);
    if(v.size()!=5 || v[0]!=n || v[1]!=n+1 || v[2]!=n+2 || v[3]!=n+3 || v[4]!=n+4)return false;
    return v.capacity()>=5;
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
    if not (a.cxx_include/'vector').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <vector> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'vector_append_range.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'vector_append_range.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('wrong_element','void bad(){std::vector<int> v; Invalid a[2];v.append_range(a);}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable' in r.stderr or 'constraints' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_VECTOR_APPEND_RANGE_PASS')
if __name__=='__main__':
    main()
