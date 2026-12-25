# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK deque prepend_range, append_range and insert_range."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <deque>
#if !defined(__cpp_lib_containers_ranges) || __cpp_lib_containers_ranges < 202202L
#error actual containers_ranges SDK feature not enabled
#endif
struct Invalid {};
template<class R> concept CanRange=requires(std::deque<int>& v,R& r){v.prepend_range(r);v.append_range(r);};
static_assert(CanRange<int[2]>);
static_assert(!CanRange<Invalid[2]>);
"""
BODY="""
extern "C" int exercise(int n){
    std::deque<int> v;
    v.push_back(n+2);
    int a[2]={n,n+1};
    int b[2]={n+3,n+4};
    v.prepend_range(a);
    v.append_range(b);
    if(v.size()!=5 || v.front()!=n || v.back()!=n+4)return 1;
    for(int i=0;i<5;++i)if(v[i]!=n+i)return 2;
    int c[2]={n+7,n+8};
    auto it=v.insert_range(v.begin()+2,c);
    if(v.size()!=7 || it!=v.begin()+2 || *it!=n+7 || v[3]!=n+8 || v[4]!=n+2 || v.back()!=n+4)return 3;
    return 0;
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
    if not (a.cxx_include/'deque').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <deque> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'deque_ranges.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'deque_ranges.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('wrong_prepend','void bad(){std::deque<int> v; Invalid a[2];v.prepend_range(a);}'),('wrong_append','void bad(){std::deque<int> v; Invalid a[2];v.append_range(a);}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable' in r.stderr or 'constraints' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_DEQUE_RANGES_PASS')
if __name__=='__main__':
    main()
