# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK vector insert_range and assign_range."""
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
template<class R> concept CanRange=requires(std::vector<int>& v,R& r){v.insert_range(v.begin(),r);v.assign_range(r);};
static_assert(CanRange<int[2]>);
static_assert(!CanRange<Invalid[2]>);
constexpr bool probe(int n){
    std::vector<int> v;
    v.reserve(4);
    if(v.capacity()!=4)return false;
    v.push_back(n);
    v.push_back(n+3);
    int a[2]={n+1,n+2};
    auto i=v.insert_range(v.begin()+1,a);
    if(i!=v.begin()+1 || *i!=n+1 || v.size()!=4 || v[0]!=n || v[1]!=n+1 || v[2]!=n+2 || v[3]!=n+3)return false;
    int b[2]={n+4,n+5};
    auto j=v.insert_range(v.end(),b);
    if(j!=v.begin()+4 || *j!=n+4 || v.size()!=6 || v[0]!=n || v[3]!=n+3 || v[5]!=n+5)return false;
    v.assign_range(a);
    return v.size()==2 && v[0]==n+1 && v[1]==n+2;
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
        src=d/'vector_insert_assign_range.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'vector_insert_assign_range.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('wrong_insert','void bad(){std::vector<int> v; Invalid a[2];v.insert_range(v.begin(),a);}'),('wrong_assign','void bad(){std::vector<int> v; Invalid a[2];v.assign_range(a);}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable' in r.stderr or 'constraints' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_VECTOR_INSERT_ASSIGN_RANGE_PASS')
if __name__=='__main__':
    main()
