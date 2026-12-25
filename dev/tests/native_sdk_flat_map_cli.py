# SPDX-License-Identifier: Apache-2.0
"""Actual packaged C++23 SDK flat_map ordering, uniqueness and mapped mutation."""
import argparse
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

PREFIX="""
#include <flat_map>
#if !defined(__cpp_lib_flat_map) || __cpp_lib_flat_map < 202207L
#error actual flat_map SDK feature not enabled
#endif
using S=std::flat_map<int,int>;
static_assert(std::is_same_v<S::key_type,int>);
"""
BODY="""
extern "C" int exercise(int n){
    S s;
    s.try_emplace(n+2,20);
    s.try_emplace(n,0);
    s.try_emplace(n+1,10);
    auto r=s.try_emplace(n+2,99);
    if(r.second || r.first->second!=20 || s.size()!=3)return 1;
    auto i=s.begin();
    if(i->first!=n || i->second!=0)return 2;
    ++i;
    if(i->first!=n+1 || i->second!=10)return 3;
    i->second=15;
    if(s.at(n+1)!=15 || s.contains(n+3))return 4;
    s.insert_or_assign(n+2,25);
    if(s.at(n+2)!=25 || s.size()!=3)return 5;
    if(s.erase(n+1)!=1 || s.contains(n+1) || s.size()!=2)return 6;
    return s.erase(n+1)==0?0:7;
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
    if not (a.cxx_include/'flat_map').is_file() or not (a.target_include/'bits/c++config.h').is_file():
        p.error('actual SDK <flat_map> and target c++config.h required')
    profile=[str(a.compiler.resolve()),'--backend=native','--compile-device=cpu','--target=linux',
             '-std=c++23','-D_POSIX_C_SOURCE=200809L','-I'+str(a.cxx_include.resolve()),
             '-I'+str(a.target_include.resolve()),*('-I'+str(x.resolve()) for x in a.include)]
    with TemporaryDirectory() as tmp:
        d=Path(tmp)
        src=d/'flat_map.cpp'
        src.write_text(PREFIX+BODY,encoding='ascii')
        obj=d/'flat_map.o'
        r=subprocess.run(profile+['-c',str(src),'-o',str(obj)],capture_output=True,text=True,timeout=120)
        assert r.returncode==0,r.stderr
        h=d/'host.cpp'
        h.write_text('extern "C" int exercise(int);\nint main(){return exercise(17)||exercise(-5);}\n',encoding='ascii')
        exe=d/'test'
        subprocess.run([str(a.elf_host_linker.resolve()),str(h),str(obj),'-L'+str(a.sdk_lib.resolve()),'-Wl,-rpath,'+str(a.sdk_lib.resolve()),'-lstdc++','-o',str(exe)],check=True,timeout=60)
        subprocess.run([str(exe)],check=True,timeout=20)
        for name,op in [('key_write','void bad(){S s;s.try_emplace(1,2);s.begin()->first=3;}')]:
            bad=d/(name+'.cpp')
            bad.write_text(PREFIX+op+'\n',encoding='ascii')
            r=subprocess.run(profile+['-c',str(bad),'-o',str(d/'bad.o')],capture_output=True,text=True,timeout=120)
            assert r.returncode!=0 and ('const' in r.stderr or 'modifiable' in r.stderr or 'read-only' in r.stderr),(name,r.stderr)
        print('NATIVE_SDK_FLAT_MAP_PASS')
if __name__=='__main__':
    main()
