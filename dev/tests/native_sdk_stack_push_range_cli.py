# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK stack push_range."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <stack>
#include <vector>
#if !defined(__cpp_lib_containers_ranges) || __cpp_lib_containers_ranges < 202202L
#error actual containers_ranges SDK feature not enabled
#endif
using S=std::stack<int,std::vector<int>>;
struct Invalid {};
template<class R> concept CanPush=requires(S& s,R& r){s.push_range(r);};
static_assert(CanPush<int[3]>);
static_assert(!CanPush<Invalid[3]>);
"""
BODY="""
extern "C" int exercise(int n){
    S s;
    s.push(n);
    int a[3]={n+1,n+2,n+3};
    s.push_range(a);
    if(s.size()!=4)return 1;
    for(int j=3;j>=0;--j){
        if(s.empty() || s.top()!=n+j)return 2;
        s.pop();
    }
    return s.empty()?0:3;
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
    if not (a.cxx_include/'stack').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <stack> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'stack_push_range.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'stack_push_range.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('wrong_element','void bad(){S s; Invalid a[2];s.push_range(a);}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('no viable' in r.stderr or 'constraints' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_STACK_PUSH_RANGE_PASS')
if __name__=='__main__':
    main()
