# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK flat_multiset ordering and multiplicity."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <flat_set>
#if !defined(__cpp_lib_flat_set) || __cpp_lib_flat_set < 202207L
#error actual flat_set SDK feature not enabled
#endif
using S=std::flat_multiset<int>;
static_assert(std::is_same_v<S::value_type,int>);
"""
BODY="""
extern "C" int exercise(int n){
    S s;
    s.insert(n+2);
    s.insert(n);
    s.insert(n+1);
    auto r=s.insert(n+2);
    if(*r!=n+2 || s.size()!=4 || s.count(n+2)!=2)return 1;
    auto i=s.begin();
    if(*i++!=n || *i++!=n+1 || *i++!=n+2 || *i++!=n+2 || i!=s.end())return 2;
    auto e=s.equal_range(n+2);
    if(e.second-e.first!=2 || *e.first!=n+2 || e.second!=s.end())return 3;
    if(s.erase(n+2)!=2 || s.size()!=2 || s.contains(n+2))return 4;
    return s.erase(n+2)==0?0:5;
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
    if not (a.cxx_include/'flat_set').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <flat_set> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'flat_multiset.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'flat_multiset.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('key_write','void bad(){S s;s.insert(1);*s.begin()=2;}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('const' in r.stderr or 'modifiable' in r.stderr or 'read-only' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_FLAT_MULTISET_PASS')
if __name__=='__main__':
    main()
