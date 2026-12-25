# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK forward_list prepend_range and insert_range_after."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <forward_list>
#if !defined(__cpp_lib_containers_ranges) || __cpp_lib_containers_ranges < 202202L
#error actual containers_ranges SDK feature not enabled
#endif
struct Invalid {};
template<class R> concept CanRange=requires(std::forward_list<int>& v,R& r){v.prepend_range(r);v.insert_range_after(v.before_begin(),r);};
static_assert(CanRange<int[2]>);
static_assert(!CanRange<Invalid[2]>);
"""
BODY="""
extern "C" int exercise(int n){
    std::forward_list<int> v;
    v.push_front(n+2);
    auto i=v.begin();
    const int* addr=&*i;
    int a[2]={n,n+1};
    int b[2]={n+3,n+4};
    v.prepend_range(a);
    auto last=v.insert_range_after(i,b);
    if(&*i!=addr || *i!=n+2 || *last!=n+4)return 1;
    if(++last!=v.end())return 2;
    int expected=n;
    for(int x:v)if(x!=expected++)return 3;
    return expected==n+5?0:4;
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
    if not (a.cxx_include/'forward_list').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <forward_list> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'forward_list_ranges.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'forward_list_ranges.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('wrong_prepend','void bad(){std::forward_list<int> v; Invalid a[2];v.prepend_range(a);}'),('wrong_insert','void bad(){std::forward_list<int> v; Invalid a[2];v.insert_range_after(v.before_begin(),a);}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable' in r.stderr or 'constraints' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_FORWARD_LIST_RANGES_PASS')
if __name__=='__main__':
    main()
